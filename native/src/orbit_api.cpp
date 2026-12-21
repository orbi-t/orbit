#include "orbit_api.h"

#include <orbis/Http.h>
#include <orbis/Net.h>
#include <orbis/Ssl.h>
#include <orbis/Sysmodule.h>

#include <cstdio>
#include <cstring>
#include <ctime>
#include <sys/stat.h>

namespace {
const char *kBootstrapUrl = "https://orbit.lxi.be/v1/bootstrap";
const char *kTokenPath = "/data/orbit_access_token";
const size_t kMaxResponseSize = 1024 * 1024;
const char *kUserAgent = "ORBIT-PS4/1.02";

std::string jsonString(const std::string &value) {
    std::string output = "\"";
    for (unsigned char c : value) {
        switch (c) {
            case '"': output += "\\\""; break;
            case '\\': output += "\\\\"; break;
            case '\b': output += "\\b"; break;
            case '\f': output += "\\f"; break;
            case '\n': output += "\\n"; break;
            case '\r': output += "\\r"; break;
            case '\t': output += "\\t"; break;
            default:
                if (c < 0x20) return "";
                output.push_back(static_cast<char>(c));
        }
    }
    output.push_back('"');
    return output;
}

void collectTitles(const JsonValue &data, std::vector<std::string> &titles) {
    if (titles.size() >= 6) return;
    const JsonValue *items = &data;
    if (items->type == JsonValue::Object) {
        const JsonValue &results = data.get("results");
        const JsonValue &nestedItems = data.get("items");
        items = results.type == JsonValue::Array ? &results : &nestedItems;
    }
    if (items->type != JsonValue::Array) return;

    for (const JsonValue &item : items->array) {
        std::string title = item.get("title").stringOr();
        if (title.empty()) title = item.get("name").stringOr();
        if (!title.empty()) titles.push_back(title);
        if (titles.size() == 6) break;
    }
}

const JsonValue *firstItem(const JsonValue &data) {
    if (data.type == JsonValue::Array) {
        return data.array.empty() ? nullptr : &data.array[0];
    }
    return &data;
}
}

OrbitApi::OrbitApi()
    : state_(Starting),
      intervalSeconds_(5),
      nextAttempt_(0),
      httpReady_(false),
      netPoolId_(-1),
      sslContextId_(-1),
      httpContextId_(-1) {}

bool OrbitApi::initialize() {
    if (sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NET) < 0 ||
        sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SSL) < 0 ||
        sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_HTTP) < 0) {
        message_ = "NETWORK MODULES UNAVAILABLE";
        state_ = Offline;
        return false;
    }

    if (sceNetInit() < 0) {
        message_ = "NETWORK INITIALIZATION FAILED";
        state_ = Offline;
        return false;
    }

    netPoolId_ = sceNetPoolCreate("orbitNetPool", 1024 * 1024, 0);
    if (netPoolId_ < 0) {
        message_ = "NETWORK MEMORY POOL FAILED";
        state_ = Offline;
        return false;
    }

    sslContextId_ = sceSslInit(SSL_POOLSIZE);
    if (sslContextId_ < 0) {
        message_ = "TLS INITIALIZATION FAILED";
        state_ = Offline;
        return false;
    }

    httpContextId_ = sceHttpInit(netPoolId_, sslContextId_, LIBHTTP_POOLSIZE);
    if (httpContextId_ < 0) {
        message_ = "HTTP INITIALIZATION FAILED";
        state_ = Offline;
        return false;
    }

    httpReady_ = true;
    FILE *tokenFile = fopen(kTokenPath, "rb");
    if (tokenFile) {
        char buffer[2048];
        size_t count = fread(buffer, 1, sizeof(buffer) - 1, tokenFile);
        fclose(tokenFile);
        buffer[count] = '\0';
        while (count > 0 && (buffer[count - 1] == '\n' || buffer[count - 1] == '\r')) {
            buffer[--count] = '\0';
        }
        accessToken_.assign(buffer, count);
        for (char c : accessToken_) {
            if (static_cast<unsigned char>(c) < 0x21 || c == 0x7f) {
                accessToken_.clear();
                break;
            }
        }
    }

    message_ = "CONNECTING TO ORBIT CLOUD";
    return true;
}

void OrbitApi::tick() {
    if (!httpReady_) return;
    long now = static_cast<long>(time(nullptr));
    if (now < nextAttempt_) return;

    if (apiBase_.empty()) {
        if (!discover()) {
            state_ = Offline;
            message_ = "ORBIT CLOUD OFFLINE - RETRYING";
            nextAttempt_ = now + 15;
            return;
        }
        nextAttempt_ = now;
    }

    if (!accessToken_.empty() && state_ != Activated) {
        if (validateToken()) {
            state_ = Activated;
            message_ = "CONNECTED TO ORBIT CLOUD";
            loadHomeData();
        } else {
            if (state_ == Offline) return;
            accessToken_.clear();
            clearToken();
            nextAttempt_ = now;
        }
        return;
    }

    if (state_ == Starting || state_ == Offline || state_ == Failed) {
        beginActivation();
        return;
    }

    if (state_ == ActivationPending) {
        pollActivation();
        nextAttempt_ = now + intervalSeconds_;
    }
}

void OrbitApi::retry() {
    nextAttempt_ = 0;
    if (state_ == Offline || state_ == Failed) {
        apiBase_.clear();
        state_ = Starting;
    }
}

void OrbitApi::revoke() {
    if (!accessToken_.empty()) {
        int status = 0;
        std::string body;
        request("POST", endpoint("/device/revoke"), "{}", accessToken_, status, body);
    }
    accessToken_.clear();
    clearToken();
    userCode_.clear();
    deviceCode_.clear();
    apiBase_.clear();
    state_ = Starting;
    nextAttempt_ = 0;
}

bool OrbitApi::discover() {
    int status = 0;
    std::string response;
    if (!request("GET", kBootstrapUrl, "", "", status, response) ||
        status < 200 || status >= 300) {
        return false;
    }

    JsonValue root;
    if (!JsonValue::parse(response, root) || !root.get("ok").truthy()) return false;
    const JsonValue &data = root.get("data");
    std::string discoveredBase = data.get("api_base").stringOr();
    if (discoveredBase.empty() || discoveredBase.compare(0, 8, "https://") != 0) {
        return false;
    }
    while (!discoveredBase.empty() && discoveredBase[discoveredBase.size() - 1] == '/') {
        discoveredBase.erase(discoveredBase.size() - 1);
    }
    apiBase_ = discoveredBase;
    activationUrl_ = data.get("activation_url").stringOr();
    message_ = "ORBIT CLOUD FOUND";
    return true;
}

bool OrbitApi::validateToken() {
    JsonValue data;
    int status = 0;
    if (!getJson("/me", accessToken_, data, status)) {
        if (status == 401 || status == 403) return false;
        state_ = Offline;
        message_ = "CLOUD UNREACHABLE - RETRY";
        nextAttempt_ = static_cast<long>(time(nullptr)) + 15;
        return false;
    }
    return true;
}

bool OrbitApi::beginActivation() {
    JsonValue data;
    int status = 0;
    if (!postJson("/device/code", "{\"device_name\":\"PlayStation 4\"}", "", data, status)) {
        state_ = Offline;
        message_ = "DEVICE LINK REQUEST FAILED";
        nextAttempt_ = static_cast<long>(time(nullptr)) + 15;
        return false;
    }

    deviceCode_ = data.get("device_code").stringOr();
    userCode_ = data.get("user_code").stringOr();
    verificationUrl_ = data.get("verification_uri_complete").stringOr();
    if (verificationUrl_.empty()) verificationUrl_ = data.get("verification_uri").stringOr(activationUrl_);
    int expiresIn = static_cast<int>(data.get("expires_in").number);
    intervalSeconds_ = static_cast<int>(data.get("interval").number);
    if (intervalSeconds_ < 1 || intervalSeconds_ > 60) intervalSeconds_ = 5;

    if (deviceCode_.empty() || userCode_.empty()) {
        state_ = Failed;
        message_ = "INVALID LINK RESPONSE";
        return false;
    }

    state_ = ActivationPending;
    message_ = expiresIn > 0 ? "LINK THIS DEVICE TO YOUR ORBIT ACCOUNT" : "ENTER LINK CODE ON ORBIT SITE";
    nextAttempt_ = static_cast<long>(time(nullptr)) + intervalSeconds_;
    return true;
}

void OrbitApi::pollActivation() {
    JsonValue data;
    int status = 0;
    std::string encodedDeviceCode = jsonString(deviceCode_);
    if (encodedDeviceCode.empty()) {
        state_ = Failed;
        message_ = "INVALID DEVICE CODE";
        return;
    }
    std::string body = "{\"device_code\":" + encodedDeviceCode + "}";
    if (!postJson("/device/status", body, "", data, status)) {
        message_ = "WAITING FOR ORBIT CLOUD";
        return;
    }

    std::string activationState = data.get("status").stringOr();
    if (activationState == "pending") {
        message_ = "WAITING FOR DEVICE APPROVAL";
    } else if (activationState == "activated") {
        std::string token = data.get("access_token").stringOr();
        if (token.empty()) {
            state_ = Failed;
            message_ = "ACTIVATION TOKEN MISSING";
            return;
        }
        saveToken(token);
        accessToken_ = token;
        deviceCode_.clear();
        userCode_.clear();
        verificationUrl_.clear();
        state_ = Activated;
        message_ = "DEVICE LINKED";
        loadHomeData();
    } else if (activationState == "denied") {
        state_ = Failed;
        message_ = "DEVICE LINK WAS DENIED";
    } else if (activationState == "expired" ||
               activationState == "already_delivered" ||
               activationState == "invalid_device_code") {
        deviceCode_.clear();
        userCode_.clear();
        verificationUrl_.clear();
        state_ = Starting;
        message_ = "REQUESTING A NEW LINK CODE";
        nextAttempt_ = 0;
    } else {
        state_ = Failed;
        message_ = "UNKNOWN DEVICE LINK STATUS";
    }
}

void OrbitApi::loadHomeData() {
    movieTitles_.clear();
    seriesTitles_.clear();
    categories_.clear();

    JsonValue data;
    int status = 0;
    if (getJson("/ui/config", accessToken_, data, status)) {
        const JsonValue *config = firstItem(data);
        if (config && config->type == JsonValue::Object) {
            remoteTitle_ = config->get("hero_title").stringOr();
            if (remoteTitle_.empty()) remoteTitle_ = config->get("app_name").stringOr();
            if (remoteTitle_.empty()) remoteTitle_ = config->get("title").stringOr();
            std::string announcement = config->get("announcement").stringOr();
            if (!announcement.empty()) announcement_ = announcement;
        }
        message_ = "REMOTE UI SETTINGS LOADED";
    }
    if (getJson("/announcements", accessToken_, data, status)) {
        const JsonValue &items = data.type == JsonValue::Array
            ? data : data.get("items");
        if (!items.array.empty()) {
            const JsonValue &first = items.array[0];
            announcement_ = first.get("title").stringOr();
            if (announcement_.empty()) announcement_ = first.get("message").stringOr();
            if (announcement_.empty()) announcement_ = first.get("body").stringOr();
            message_ = "ORBIT ANNOUNCEMENT AVAILABLE";
        }
    }
    if (getJson("/movies/trending", accessToken_, data, status)) {
        collectTitles(data, movieTitles_);
    }
    if (getJson("/movies/popular?page=1", accessToken_, data, status)) {
        collectTitles(data, movieTitles_);
    }
    if (getJson("/series/trending", accessToken_, data, status)) {
        collectTitles(data, seriesTitles_);
    }
    if (getJson("/series/popular?page=1", accessToken_, data, status)) {
        collectTitles(data, seriesTitles_);
    }
    if (getJson("/catalog/movies?page=1&limit=20", accessToken_, data, status)) {
        collectTitles(data, movieTitles_);
    }
    if (getJson("/catalog/series?page=1&limit=20", accessToken_, data, status)) {
        collectTitles(data, seriesTitles_);
    }
    if (getJson("/categories", accessToken_, data, status)) {
        collectTitles(data, categories_);
    }
    if (!movieTitles_.empty() || !seriesTitles_.empty()) {
        message_ = "ORBIT CATALOG LOADED";
    }
}

bool OrbitApi::request(const std::string &method, const std::string &url,
                       const std::string &body, const std::string &token, int &status,
                       std::string &response) {
    if (!httpReady_) return false;

    int templateId = sceHttpCreateTemplate(httpContextId_, kUserAgent,
                                            ORBIS_HTTP_VERSION_1_1, 1);
    if (templateId < 0) return false;
    sceHttpSetConnectTimeOut(templateId, 15 * 1000 * 1000);
    sceHttpSetSendTimeOut(templateId, 15 * 1000 * 1000);
    int connectionId = sceHttpCreateConnectionWithURL(templateId, url.c_str(), 0);
    if (connectionId < 0) {
        sceHttpDeleteTemplate(templateId);
        return false;
    }

    int methodId = method == "POST" ? ORBIS_METHOD_POST : ORBIS_METHOD_GET;
    int requestId = sceHttpCreateRequestWithURL(connectionId, methodId,
                                                 url.c_str(), body.size());
    if (requestId < 0) {
        sceHttpDeleteConnection(connectionId);
        sceHttpDeleteTemplate(templateId);
        return false;
    }

    sceHttpAddRequestHeader(requestId, "Accept", "application/json", 0);
    if (method == "POST") {
        sceHttpAddRequestHeader(requestId, "Content-Type", "application/json", 0);
    }
    if (!token.empty()) {
        std::string authorization = "Bearer " + token;
        sceHttpAddRequestHeader(requestId, "Authorization", authorization.c_str(), 0);
    }

    bool ok = sceHttpSendRequest(requestId,
        body.empty() ? nullptr : body.data(), body.size()) >= 0;
    int32_t responseStatus = 0;
    if (ok) ok = sceHttpGetStatusCode(requestId, &responseStatus) >= 0;
    status = responseStatus;

    if (ok) {
        char buffer[8192];
        while (true) {
            int count = sceHttpReadData(requestId, buffer, sizeof(buffer));
            if (count < 0) {
                ok = false;
                break;
            }
            if (count == 0) break;
            if (response.size() + static_cast<size_t>(count) > kMaxResponseSize) {
                ok = false;
                break;
            }
            response.append(buffer, static_cast<size_t>(count));
        }
    }

    sceHttpDeleteRequest(requestId);
    sceHttpDeleteConnection(connectionId);
    sceHttpDeleteTemplate(templateId);
    return ok;
}

bool OrbitApi::getJson(const std::string &path, const std::string &token,
                       JsonValue &data, int &status) {
    std::string response;
    if (!request("GET", endpoint(path), "", token, status, response)) return false;
    JsonValue root;
    if (!JsonValue::parse(response, root) || !root.get("ok").truthy()) return false;
    data = root.get("data");
    return true;
}

bool OrbitApi::postJson(const std::string &path, const std::string &body,
                        const std::string &token, JsonValue &data, int &status) {
    std::string response;
    if (!request("POST", endpoint(path), body, token, status, response)) return false;
    JsonValue root;
    if (!JsonValue::parse(response, root) || !root.get("ok").truthy()) return false;
    data = root.get("data");
    return true;
}

void OrbitApi::saveToken(const std::string &token) {
    FILE *file = fopen(kTokenPath, "wb");
    if (!file) return;
    fwrite(token.data(), 1, token.size(), file);
    fclose(file);
    chmod(kTokenPath, 0600);
}

void OrbitApi::clearToken() {
    remove(kTokenPath);
}

std::string OrbitApi::endpoint(const std::string &path) const {
    return apiBase_ + path;
}

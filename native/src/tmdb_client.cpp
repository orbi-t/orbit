#include "tmdb_client.h"
#include "tmdb_config.h"

#include <orbis/Http.h>
#include <orbis/Net.h>
#include <orbis/Ssl.h>
#include <orbis/Sysmodule.h>

#include <cstdio>
#include <cstdlib>
#include <sys/stat.h>

namespace {
const char *kApiBase = "https://api.themoviedb.org/3";
const char *kImageBase = "https://image.tmdb.org/t/p/";
const char *kUserAgent = "ORBIT-PS4/2.0";
const size_t kMaxJsonBytes = 2 * 1024 * 1024;
const size_t kMaxImageBytes = 8 * 1024 * 1024;

std::string numberString(double value) {
    char buffer[32];
    snprintf(buffer, sizeof(buffer), "%.1f", value);
    return buffer;
}
}

TMDBClient::TMDBClient()
    : netPoolId_(-1), sslContextId_(-1), httpContextId_(-1), ready_(false) {}

bool TMDBClient::initialize() {
    if (ORBIT_TMDB_API_KEY[0] == '\0') {
        error_ = "TMDB API KEY NOT CONFIGURED";
        return false;
    }
    if (sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NET) < 0 ||
        sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SSL) < 0 ||
        sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_HTTP) < 0) {
        error_ = "NETWORK MODULES UNAVAILABLE";
        return false;
    }
    if (sceNetInit() < 0) {
        error_ = "NETWORK INITIALIZATION FAILED";
        return false;
    }
    netPoolId_ = sceNetPoolCreate("orbitTmdbPool", 1024 * 1024, 0);
    if (netPoolId_ < 0) {
        error_ = "NETWORK MEMORY POOL FAILED";
        return false;
    }
    sslContextId_ = sceSslInit(SSL_POOLSIZE);
    if (sslContextId_ < 0) {
        error_ = "TLS INITIALIZATION FAILED";
        return false;
    }
    httpContextId_ = sceHttpInit(netPoolId_, sslContextId_, LIBHTTP_POOLSIZE);
    if (httpContextId_ < 0) {
        error_ = "HTTP INITIALIZATION FAILED";
        return false;
    }
    ready_ = true;
    mkdir("/data/orbit", 0777);
    return true;
}

bool TMDBClient::section(const std::string &path, const std::string &type,
                         std::vector<TMDBItem> &items) {
    JsonValue root;
    if (!getJson(path, root)) return false;
    const JsonValue &results = root.get("results");
    if (results.type != JsonValue::Array) {
        error_ = "INVALID TMDB RESPONSE";
        return false;
    }
    items.clear();
    for (const JsonValue &entry : results.array) {
        TMDBItem item;
        if (normalize(entry, type, item) &&
            (!item.poster.empty() || !item.backdrop.empty())) {
            items.push_back(item);
            if (items.size() >= 18) break;
        }
    }
    return true;
}

bool TMDBClient::search(const std::string &query, const std::string &type,
                        std::vector<TMDBItem> &items) {
    std::string endpoint = type == "movie" ? "/search/movie" :
                           type == "tv" ? "/search/tv" : "/search/multi";
    endpoint += "?query=" + encode(query) + "&include_adult=false";
    return section(endpoint, "", items);
}

bool TMDBClient::details(const std::string &type, int id, TMDBItem &item) {
    if (type != "movie" && type != "tv") {
        error_ = "INVALID CONTENT TYPE";
        return false;
    }
    JsonValue root;
    if (!getJson("/" + type + "/" + std::to_string(id), root)) return false;
    return normalize(root, type, item);
}

bool TMDBClient::downloadImage(const std::string &imagePath,
                               const std::string &destination,
                               const std::string &size) {
    if (imagePath.empty()) return false;
    std::string response;
    if (!request(std::string(kImageBase) + size + imagePath, response, kMaxImageBytes))
        return false;
    const bool png = response.size() >= 8 && response[0] == '\x89' &&
                     response.compare(1, 3, "PNG") == 0;
    const bool jpeg = response.size() >= 3 &&
                      static_cast<unsigned char>(response[0]) == 0xFF &&
                      static_cast<unsigned char>(response[1]) == 0xD8 &&
                      static_cast<unsigned char>(response[2]) == 0xFF;
    if (!png && !jpeg) {
        error_ = "INVALID TMDB IMAGE";
        return false;
    }
    const std::string temporary = destination + ".tmp";
    FILE *file = fopen(temporary.c_str(), "wb");
    if (!file) {
        error_ = "IMAGE CACHE IS NOT WRITABLE";
        return false;
    }
    bool ok = fwrite(response.data(), 1, response.size(), file) == response.size();
    fclose(file);
    if (!ok) {
        remove(temporary.c_str());
        error_ = "IMAGE CACHE WRITE FAILED";
        return false;
    }
    if (rename(temporary.c_str(), destination.c_str()) != 0) {
        remove(temporary.c_str());
        error_ = "IMAGE CACHE FINALIZE FAILED";
        return false;
    }
    return true;
}

std::string TMDBClient::cachedImagePath(const std::string &imagePath,
                                        const std::string &size) const {
    std::string filename;
    for (unsigned char c : imagePath) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '.' || c == '-') {
            filename.push_back(static_cast<char>(c));
        }
    }
    return "/data/orbit/" + size + "_" + filename + ".png";
}

const std::string &TMDBClient::error() const {
    return error_;
}

bool TMDBClient::request(const std::string &url, std::string &response,
                         size_t maxBytes) {
    if (!ready_) {
        error_ = "NETWORK IS NOT READY";
        return false;
    }
    int templateId = sceHttpCreateTemplate(httpContextId_, kUserAgent,
                                            ORBIS_HTTP_VERSION_1_1, 1);
    if (templateId < 0) {
        error_ = "HTTP TEMPLATE FAILED";
        return false;
    }
    sceHttpSetConnectTimeOut(templateId, 15 * 1000 * 1000);
    sceHttpSetSendTimeOut(templateId, 15 * 1000 * 1000);
    int connectionId = sceHttpCreateConnectionWithURL(templateId, url.c_str(), 0);
    if (connectionId < 0) {
        sceHttpDeleteTemplate(templateId);
        error_ = "TMDB CONNECTION FAILED";
        return false;
    }
    int requestId = sceHttpCreateRequestWithURL(connectionId, ORBIS_METHOD_GET,
                                                 url.c_str(), 0);
    if (requestId < 0) {
        sceHttpDeleteConnection(connectionId);
        sceHttpDeleteTemplate(templateId);
        error_ = "TMDB REQUEST FAILED";
        return false;
    }
    sceHttpAddRequestHeader(requestId, "Accept", "application/json,image/png,image/jpeg", 0);
    bool ok = sceHttpSendRequest(requestId, nullptr, 0) >= 0;
    int32_t status = 0;
    if (ok) ok = sceHttpGetStatusCode(requestId, &status) >= 0;
    if (ok && (status < 200 || status >= 300)) {
        char message[64];
        snprintf(message, sizeof(message), "TMDB HTTP ERROR %d", status);
        error_ = message;
        ok = false;
    }
    if (ok) {
        char buffer[8192];
        while (true) {
            int count = sceHttpReadData(requestId, buffer, sizeof(buffer));
            if (count < 0) {
                error_ = "TMDB RESPONSE READ FAILED";
                ok = false;
                break;
            }
            if (count == 0) break;
            if (response.size() + static_cast<size_t>(count) > maxBytes) {
                error_ = "TMDB RESPONSE TOO LARGE";
                ok = false;
                break;
            }
            response.append(buffer, static_cast<size_t>(count));
        }
    } else if (error_.empty()) {
        error_ = "TMDB NETWORK REQUEST FAILED";
    }
    sceHttpDeleteRequest(requestId);
    sceHttpDeleteConnection(connectionId);
    sceHttpDeleteTemplate(templateId);
    return ok;
}

bool TMDBClient::getJson(const std::string &path, JsonValue &root) {
    std::string response;
    if (!request(apiUrl(path), response, kMaxJsonBytes)) return false;
    if (!JsonValue::parse(response, root) || root.type != JsonValue::Object) {
        error_ = "TMDB RETURNED INVALID JSON";
        return false;
    }
    if (root.get("status_code").type == JsonValue::Number) {
        error_ = root.get("status_message").stringOr("TMDB API ERROR");
        return false;
    }
    error_.clear();
    return true;
}

std::string TMDBClient::apiUrl(const std::string &path) const {
    std::string url = std::string(kApiBase) + path;
    url += path.find('?') == std::string::npos ? "?api_key=" : "&api_key=";
    url += ORBIT_TMDB_API_KEY;
    url += "&language=en-US";
    if (path.find("search/") != std::string::npos) url += "&page=1";
    return url;
}

std::string TMDBClient::encode(const std::string &value) {
    static const char hex[] = "0123456789ABCDEF";
    std::string output;
    for (unsigned char c : value) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
            output.push_back(static_cast<char>(c));
        } else {
            output.push_back('%');
            output.push_back(hex[c >> 4]);
            output.push_back(hex[c & 0x0F]);
        }
    }
    return output;
}

bool TMDBClient::normalize(const JsonValue &value, const std::string &forcedType,
                           TMDBItem &item) {
    if (value.get("id").type != JsonValue::Number) return false;
    item.id = static_cast<int>(value.get("id").number);
    item.type = forcedType.empty() ? value.get("media_type").stringOr() : forcedType;
    if (item.type.empty()) item.type = value.get("first_air_date").type == JsonValue::String ? "tv" : "movie";
    if (item.type != "movie" && item.type != "tv") return false;
    item.title = value.get("title").stringOr();
    if (item.title.empty()) item.title = value.get("name").stringOr();
    if (item.title.empty()) item.title = "UNTITLED";
    item.overview = value.get("overview").stringOr();
    item.poster = value.get("poster_path").stringOr();
    item.backdrop = value.get("backdrop_path").stringOr();
    item.year = value.get("release_date").stringOr();
    if (item.year.empty()) item.year = value.get("first_air_date").stringOr();
    if (item.year.size() > 4) item.year.resize(4);
    item.rating = value.get("vote_average").type == JsonValue::Number
                      ? numberString(value.get("vote_average").number) : "N/A";
    return true;
}

#ifndef ORBIT_API_H
#define ORBIT_API_H

#include <string>
#include <vector>

#include "json_value.h"

class OrbitApi {
public:
    enum State {
        Starting,
        Offline,
        ActivationPending,
        Activated,
        Failed
    };

    OrbitApi();
    bool initialize();
    void tick();
    void retry();
    void revoke();

    State state() const { return state_; }
    const std::string &message() const { return message_; }
    const std::string &userCode() const { return userCode_; }
    const std::string &verificationUrl() const { return verificationUrl_; }
    const std::string &remoteTitle() const { return remoteTitle_; }
    const std::string &announcement() const { return announcement_; }
    const std::vector<std::string> &movieTitles() const { return movieTitles_; }
    const std::vector<std::string> &seriesTitles() const { return seriesTitles_; }
    const std::vector<std::string> &categories() const { return categories_; }

private:
    bool request(const std::string &method, const std::string &url,
                 const std::string &body, const std::string &token,
                 int &status, std::string &response);
    bool getJson(const std::string &path, const std::string &token,
                 JsonValue &data, int &status);
    bool postJson(const std::string &path, const std::string &body,
                  const std::string &token, JsonValue &data, int &status);
    bool discover();
    bool validateToken();
    bool beginActivation();
    void pollActivation();
    void loadHomeData();
    void saveToken(const std::string &token);
    void clearToken();
    std::string endpoint(const std::string &path) const;

    State state_;
    std::string apiBase_;
    std::string activationUrl_;
    std::string deviceCode_;
    std::string userCode_;
    std::string verificationUrl_;
    std::string accessToken_;
    std::string message_;
    std::string remoteTitle_;
    std::string announcement_;
    int intervalSeconds_;
    long nextAttempt_;
    bool httpReady_;
    int netPoolId_;
    int sslContextId_;
    int httpContextId_;
    std::vector<std::string> movieTitles_;
    std::vector<std::string> seriesTitles_;
    std::vector<std::string> categories_;
};

#endif

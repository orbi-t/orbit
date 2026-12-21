#ifndef ORBIT_TMDB_CLIENT_H
#define ORBIT_TMDB_CLIENT_H

#include <string>
#include <vector>

#include "json_value.h"

struct TMDBItem {
    int id;
    std::string type;
    std::string title;
    std::string overview;
    std::string poster;
    std::string backdrop;
    std::string year;
    std::string rating;
};

class TMDBClient {
public:
    TMDBClient();
    bool initialize();
    bool section(const std::string &path, const std::string &type,
                 std::vector<TMDBItem> &items);
    bool search(const std::string &query, const std::string &type,
                std::vector<TMDBItem> &items);
    bool details(const std::string &type, int id, TMDBItem &item);
    bool downloadImage(const std::string &imagePath, const std::string &destination,
                       const std::string &size);
    std::string cachedImagePath(const std::string &imagePath,
                                const std::string &size) const;
    const std::string &error() const;

private:
    int netPoolId_;
    int sslContextId_;
    int httpContextId_;
    bool ready_;
    std::string error_;

    bool request(const std::string &url, std::string &response, size_t maxBytes);
    bool getJson(const std::string &path, JsonValue &root);
    std::string apiUrl(const std::string &path) const;
    static std::string encode(const std::string &value);
    static bool normalize(const JsonValue &value, const std::string &forcedType,
                          TMDBItem &item);
};

#endif

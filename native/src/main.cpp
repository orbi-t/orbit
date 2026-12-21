#include <algorithm>
#include <atomic>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <memory>
#include <map>
#include <deque>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
#include <graphics.h>
#include <png.h>
#include <orbis/libkernel.h>
#include <orbis/Pad.h>
#include <orbis/Sysmodule.h>
#include <orbis/UserService.h>

#include "tmdb_client.h"

static const int W = 1920, H = 1080;
static Scene2D *scene = nullptr;
std::stringstream debugLogStream;

static Color rgb(uint8_t r, uint8_t g, uint8_t b) { return {r, g, b}; }

static void rect(int x, int y, int w, int h, Color c) {
    scene->DrawRectangle(x, y, w, h, c);
}

static const uint8_t FONT[][7] = {
    {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30}, {14,17,16,16,16,17,14},
    {30,17,17,17,17,17,30}, {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
    {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17}, {14,4,4,4,4,4,14},
    {7,2,2,2,18,18,12}, {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17}, {14,17,17,17,17,17,14},
    {30,17,17,30,16,16,16}, {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4}, {17,17,17,17,17,17,14},
    {17,17,17,17,17,10,4}, {17,17,17,21,21,21,10}, {17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4}, {31,1,2,4,8,16,31}
};
static const uint8_t DIGITS[][7] = {
    {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14}, {14,17,1,2,4,8,31},
    {30,1,1,14,1,1,30}, {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8}, {14,17,17,14,17,17,14},
    {14,17,17,15,1,1,14}
};

static bool glyph(char ch, uint8_t output[7]) {
    if (ch >= 'A' && ch <= 'Z') {
        memcpy(output, FONT[ch - 'A'], 7);
        return true;
    }
    if (ch >= '0' && ch <= '9') {
        memcpy(output, DIGITS[ch - '0'], 7);
        return true;
    }
    memset(output, 0, 7);
    if (ch == '-') output[3] = 14;
    else if (ch == '.') output[6] = 4;
    else if (ch == '/') { output[0]=1; output[1]=2; output[2]=2; output[3]=4; output[4]=8; output[5]=8; output[6]=16; }
    else if (ch == ':') { output[2]=4; output[5]=4; }
    else if (ch == '?') { output[0]=14; output[1]=17; output[2]=1; output[3]=2; output[4]=4; output[6]=4; }
    else if (ch == '\'') { output[0]=4; output[1]=4; }
    else if (ch == '+') { output[2]=4; output[3]=14; output[4]=4; }
    else return false;
    return true;
}

static void text5(const char *s, int x, int y, int scale, Color c) {
    if (!s) return;
    for (; *s; ++s, x += 6 * scale) {
        char ch = *s;
        if (ch >= 'a' && ch <= 'z') ch -= 32;
        if (ch == ' ') continue;
        uint8_t g[7];
        if (!glyph(ch, g)) continue;
        for (int yy = 0; yy < 7; ++yy)
            for (int xx = 0; xx < 5; ++xx)
                if (g[yy] & (1 << (4 - xx)))
                    rect(x + xx * scale, y + yy * scale, scale, scale, c);
    }
}

class ArtworkCache {
public:
    bool draw(TMDBClient &api, const std::string &path, int x, int y, bool backdrop = false) {
        if (path.empty()) return false;
        const std::string size = backdrop ? "w500" : "w185";
        const std::string file = api.cachedImagePath(path, size);
        auto found = images_.find(file);
        if (found == images_.end()) {
            if (access(file.c_str(), F_OK) != 0) return false;
            std::unique_ptr<PNG> image(new PNG(file.c_str()));
            found = images_.insert(std::make_pair(file, std::move(image))).first;
        }
        found->second->Draw(scene, x, y);
        return true;
    }

private:
    std::map<std::string, std::unique_ptr<PNG>> images_;
};

enum Screen { Home, Search, Details, Favorites };

struct Row {
    std::string title;
    std::vector<TMDBItem> items;
};

class OrbitApp {
public:
    OrbitApp() : screen_(Home), row_(0), item_(0), searchType_(0),
                 keyboardIndex_(0), status_("CONNECTING TO TMDB") {}

    void start() {
        loaderWorker_ = std::thread([this]() {
            if (!api_.initialize()) {
                status_ = api_.error();
                contentReady_.store(true);
                return;
            }
            loadHome();
            imageWorker_ = std::thread(&OrbitApp::imageLoop, this);
        });
    }

    void update(uint32_t pressed) {
        if (!contentReady_.load()) return;
        if (pressed & ORBIS_PAD_BUTTON_CIRCLE) {
            if (screen_ == Details) {
                screen_ = previousScreen_;
            } else if (screen_ != Home) {
                screen_ = Home;
            }
            return;
        }
        if (screen_ == Details) {
            if (pressed & ORBIS_PAD_BUTTON_CROSS) toggleFavorite();
            return;
        }
        if (screen_ == Search) {
            updateSearch(pressed);
            return;
        }
        if (pressed & (ORBIS_PAD_BUTTON_L1 | ORBIS_PAD_BUTTON_R1)) {
            if (pressed & ORBIS_PAD_BUTTON_R1) {
                screen_ = screen_ == Home ? Search : screen_ == Search ? Favorites : Home;
            } else {
                screen_ = screen_ == Home ? Favorites : screen_ == Favorites ? Search : Home;
            }
            if (screen_ == Search) loadSearch();
            if (screen_ == Favorites) item_ = 0;
            return;
        }
        if (pressed & ORBIS_PAD_BUTTON_LEFT) {
            if (screen_ == Home && row_ >= 0 && item_ > 0) item_--;
            else if (screen_ == Favorites && item_ > 0) item_--;
        }
        if (pressed & ORBIS_PAD_BUTTON_RIGHT) {
            moveRight();
        }
        if (pressed & ORBIS_PAD_BUTTON_UP) {
            if (row_ > 0) { row_--; item_ = clampItem(item_); }
        }
        if (pressed & ORBIS_PAD_BUTTON_DOWN) {
            if (screen_ == Home && row_ + 1 < static_cast<int>(rows_.size())) {
                row_++; item_ = clampItem(item_);
            }
        }
        if (pressed & ORBIS_PAD_BUTTON_CROSS) {
            if (screen_ == Home && rows_.empty()) loadHome();
            else activate();
        }
        if (pressed & ORBIS_PAD_BUTTON_TRIANGLE) {
            if (screen_ == Home && !rows_.empty() && !rows_[row_].items.empty())
                openDetails(rows_[row_].items[item_], Home);
        }
    }

    void draw() {
        scene->FrameBufferFill(rgb(8, 11, 18));
        drawTopBar();
        if (screen_ == Home) drawHome();
        else if (screen_ == Search) drawSearch();
        else if (screen_ == Details) drawDetails();
        else drawFavorites();
        drawFooter();
    }

private:
    TMDBClient api_;
    ArtworkCache artwork_;
    Screen screen_, previousScreen_;
    std::vector<Row> rows_;
    std::vector<TMDBItem> searchResults_, favorites_;
    TMDBItem selected_, detail_;
    int row_, item_, searchType_, keyboardIndex_;
    std::string query_, status_;
    std::thread imageWorker_;
    std::thread loaderWorker_;
    std::atomic<bool> contentReady_{false};
    std::mutex imageMutex_, apiMutex_;
    std::deque<std::pair<std::string, std::string>> imageQueue_;
    std::set<std::string> requestedImages_;

    void queueImage(const std::string &path, bool backdrop) {
        if (path.empty()) return;
        const std::string size = backdrop ? "w500" : "w185";
        const std::string destination = api_.cachedImagePath(path, size);
        if (access(destination.c_str(), F_OK) == 0) return;
        std::lock_guard<std::mutex> lock(imageMutex_);
        if (requestedImages_.insert(destination).second)
            imageQueue_.push_back(std::make_pair(path, size));
    }

    void imageLoop() {
        for (;;) {
            std::pair<std::string, std::string> request;
            {
                std::lock_guard<std::mutex> lock(imageMutex_);
                if (!imageQueue_.empty()) {
                    request = imageQueue_.front();
                    imageQueue_.pop_front();
                }
            }
            if (request.first.empty()) {
                sceKernelUsleep(50000);
                continue;
            }
            const std::string destination = api_.cachedImagePath(request.first, request.second);
            std::lock_guard<std::mutex> apiLock(apiMutex_);
            api_.downloadImage(request.first, destination, request.second);
        }
    }

    int clampItem(int value) const {
        if (screen_ == Favorites) return favorites_.empty() ? 0 : std::min(value, static_cast<int>(favorites_.size()) - 1);
        if (rows_.empty() || rows_[row_].items.empty()) return 0;
        return std::min(value, static_cast<int>(rows_[row_].items.size()) - 1);
    }

    void drawTopBar() {
        rect(0, 0, W, 8, rgb(91, 177, 229));
        text5("ORBIT", 95, 48, 5, rgb(240, 246, 255));
        text5("MOVIES", 100, 91, 1, rgb(133, 177, 211));
        const char *labels[] = {"HOME", "SEARCH", "MY LIST"};
        const int xs[] = {1280, 1435, 1615};
        for (int i = 0; i < 3; ++i) {
            Color color = ((screen_ == Home && i == 0) || (screen_ == Search && i == 1) ||
                           (screen_ == Favorites && i == 2))
                              ? rgb(238, 246, 255) : rgb(123, 142, 164);
            text5(labels[i], xs[i], 65, 2, color);
            if ((screen_ == Home && i == 0) || (screen_ == Search && i == 1) ||
                (screen_ == Favorites && i == 2))
                rect(xs[i], 98, 65, 3, rgb(94, 186, 239));
        }
    }

    void drawHome() {
        if (!contentReady_.load()) {
            text5("CONNECTING TO TMDB", 120, 220, 3, rgb(222, 231, 241));
            text5("LOADING MOVIES AND SERIES", 120, 275, 2, rgb(105, 192, 242));
            return;
        }
        const TMDBItem *hero = rows_.empty() || rows_[0].items.empty()
                                   ? nullptr : &rows_[0].items[0];
        if (hero) {
            queueImage(hero->backdrop, true);
            artwork_.draw(api_, hero->backdrop, 1170, 170, true);
            rect(0, 125, 920, 510, rgb(8, 11, 18));
            rect(900, 125, 310, 510, rgb(8, 11, 18));
            text5("FEATURED", 120, 185, 2, rgb(105, 192, 242));
            text5(hero->title.c_str(), 120, 235, 5, rgb(247, 249, 253));
            char rating[32];
            snprintf(rating, sizeof(rating), "TMDB %s  /  %s", hero->rating.c_str(),
                     hero->year.c_str());
            text5(rating, 120, 300, 2, rgb(190, 202, 217));
            text5(hero->type == "tv" ? "SERIES" : "MOVIE", 120, 346, 2, rgb(151, 177, 201));
            rect(120, 406, 190, 57, rgb(68, 153, 213));
            text5("VIEW DETAILS", 140, 428, 2, rgb(255, 255, 255));
        } else {
            text5(status_.c_str(), 120, 220, 3, rgb(222, 231, 241));
            text5(status_ == "TMDB API KEY NOT CONFIGURED" ? "CONFIGURE TMDB KEY TO CONTINUE"
                                                            : "CHECK NETWORK OR API KEY",
                  120, 275, 2, rgb(105, 192, 242));
        }
        if (!rows_.empty()) {
            drawRow(rows_[row_], row_, 620);
            char hint[48];
            snprintf(hint, sizeof(hint), "ROW %d / %d", row_ + 1, static_cast<int>(rows_.size()));
            text5(hint, 1590, 1010, 1, rgb(126, 146, 170));
        }
    }

    void drawRow(const Row &row, int rowIndex, int y) {
        text5(row.title.c_str(), 120, y, 2, rgb(226, 234, 244));
        int selected = item_;
        int first = std::max(0, std::min(selected - 5, static_cast<int>(row.items.size()) - 6));
        for (int visible = 0; visible < 6 && first + visible < static_cast<int>(row.items.size()); ++visible) {
            const int i = first + visible;
            const int x = 120 + visible * 285;
            const bool focused = selected == i &&
                                 ((screen_ == Home && rowIndex == row_) ||
                                  screen_ == Favorites ||
                                  (screen_ == Search && !searchResults_.empty()));
            rect(x - 5, y + 34, 198, 294, focused ? rgb(100, 190, 244) : rgb(21, 28, 39));
            const std::string poster = row.items[i].poster.empty()
                                           ? row.items[i].backdrop : row.items[i].poster;
            queueImage(poster, false);
            bool drawn = artwork_.draw(api_, poster, x + 2, y + 39);
            if (!drawn) {
                rect(x + 2, y + 39, 185, 278, rgb(27, 44, 64));
                text5("ORBIT", x + 48, y + 180, 2, rgb(105, 160, 202));
            }
            std::string title = row.items[i].title;
            if (title.size() > 25) title.resize(25);
            text5(title.c_str(), x + 4, y + 322, 1, rgb(226, 234, 244));
            text5(row.items[i].rating.c_str(), x + 4, y + 342, 1, rgb(115, 191, 232));
        }
    }

    void drawSearch() {
        text5("SEARCH TMDB", 120, 155, 3, rgb(238, 244, 251));
        rect(120, 220, 1440, 66, rgb(24, 32, 45));
        rect(120, 220, 5, 66, rgb(89, 180, 231));
        text5(query_.empty() ? "TYPE WITH CONTROLLER BELOW" : query_.c_str(),
              150, 244, 2, query_.empty() ? rgb(127, 147, 170) : rgb(238, 244, 251));
        const char *types[] = {"ALL", "MOVIES", "SERIES"};
        for (int i = 0; i < 3; ++i) {
            rect(120 + i * 170, 315, 150, 44, i == searchType_ ? rgb(72, 152, 208) : rgb(24, 32, 45));
            text5(types[i], 143 + i * 170, 330, 1, rgb(241, 246, 252));
        }
        const char *keys[] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};
        if (searchResults_.empty()) for (int row = 0; row < 4; ++row) {
            int len = strlen(keys[row]);
            int start = 120 + (10 - len) * 34;
            for (int col = 0; col < len; ++col) {
                int idx = row * 10 + col;
                bool selected = keyboardIndex_ == idx;
                rect(start + col * 68, 400 + row * 62, 58, 48,
                     selected ? rgb(75, 156, 214) : rgb(26, 34, 47));
                char label[2] = {keys[row][col], '\0'};
                text5(label, start + col * 68 + 21, 415 + row * 62, 2, rgb(240, 246, 252));
            }
        }
        if (searchResults_.empty()) {
            rect(120, 660, 220, 48, keyboardIndex_ == 37 ? rgb(75, 156, 214) : rgb(32, 45, 62));
            rect(360, 660, 140, 48, keyboardIndex_ == 38 ? rgb(75, 156, 214) : rgb(32, 45, 62));
            text5("SPACE", 164, 676, 1, rgb(222, 233, 244));
            text5("DEL", 400, 676, 1, rgb(222, 233, 244));
            rect(525, 660, 220, 48, keyboardIndex_ == 39 ? rgb(86, 173, 228) : rgb(68, 153, 213));
            text5("SEARCH", 573, 676, 1, rgb(255, 255, 255));
        }
        text5(status_.c_str(), 790, 675, 1, rgb(145, 164, 185));
        if (!searchResults_.empty()) {
            for (const TMDBItem &result : searchResults_) queueImage(result.poster, false);
            Row results = {"RESULTS", searchResults_};
            drawRow(results, -1, 340);
        }
    }

    void drawDetails() {
        queueImage(detail_.backdrop.empty() ? detail_.poster : detail_.backdrop,
                   !detail_.backdrop.empty());
        artwork_.draw(api_, detail_.backdrop.empty() ? detail_.poster : detail_.backdrop,
                      1200, 170, !detail_.backdrop.empty());
        rect(0, 125, 850, 530, rgb(8, 11, 18));
        rect(650, 125, 270, 530, rgb(8, 11, 18));
        text5(detail_.type == "tv" ? "SERIES DETAILS" : "MOVIE DETAILS",
              120, 180, 2, rgb(106, 192, 242));
        std::string title = detail_.title;
        if (title.size() > 28) title.resize(28);
        text5(title.c_str(), 120, 235, 4, rgb(245, 248, 252));
        char meta[80];
        snprintf(meta, sizeof(meta), "TMDB %s   /   %s", detail_.rating.c_str(), detail_.year.c_str());
        text5(meta, 120, 295, 2, rgb(192, 204, 218));
        text5("OVERVIEW", 120, 360, 1, rgb(106, 192, 242));
        std::string overview = detail_.overview;
        if (overview.size() > 120) overview.resize(120);
        text5(overview.c_str(), 120, 395, 1, rgb(218, 227, 238));
        rect(120, 520, 200, 56, rgb(72, 154, 210));
        text5(isFavorite(detail_) ? "SAVED" : "ADD TO LIST", 140, 540, 1, rgb(255, 255, 255));
        rect(340, 520, 170, 56, rgb(28, 38, 53));
        text5("BACK", 390, 540, 1, rgb(224, 232, 241));
    }

    void drawFavorites() {
        text5("MY LIST", 120, 160, 3, rgb(238, 244, 251));
        if (favorites_.empty()) {
            text5("YOUR LIST IS EMPTY", 120, 240, 2, rgb(154, 173, 194));
            text5("OPEN A TITLE AND PRESS X TO SAVE IT", 120, 285, 1, rgb(111, 190, 235));
            return;
        }
        Row list = {"SAVED TITLES", favorites_};
        drawRow(list, -1, 220);
    }

    void drawFooter() {
        rect(0, 1035, W, 45, rgb(13, 18, 27));
        text5("D-PAD NAVIGATE", 120, 1050, 1, rgb(132, 152, 176));
        text5("X SELECT", 360, 1050, 1, rgb(132, 152, 176));
        text5("O BACK", 520, 1050, 1, rgb(132, 152, 176));
        text5("L1 PREV", 680, 1050, 1, rgb(132, 152, 176));
        text5("R1 NEXT", 840, 1050, 1, rgb(132, 152, 176));
        text5("TMDB", 1670, 1050, 1, rgb(99, 183, 231));
    }

    void loadHome() {
        std::lock_guard<std::mutex> apiLock(apiMutex_);
        status_ = "LOADING TMDB CATALOG";
        rows_.clear();
        Row trending; trending.title = "TRENDING THIS WEEK";
        Row movies; movies.title = "POPULAR MOVIES";
        Row series; series.title = "POPULAR SERIES";
        Row top; top.title = "TOP RATED";
        bool any = false;
        if (api_.section("/trending/all/week", "", trending.items) && !trending.items.empty()) {
            rows_.push_back(trending); any = true;
        }
        if (api_.section("/movie/popular", "movie", movies.items) && !movies.items.empty()) {
            rows_.push_back(movies); any = true;
        }
        if (api_.section("/tv/popular", "tv", series.items) && !series.items.empty()) {
            rows_.push_back(series); any = true;
        }
        if (api_.section("/movie/top_rated", "movie", top.items) && !top.items.empty()) {
            rows_.push_back(top); any = true;
        }
        status_ = any ? "TMDB CONNECTED" : api_.error();
        row_ = item_ = 0;
        contentReady_.store(true);
    }

    void loadSearch() {
        query_.clear();
        searchResults_.clear();
        status_ = "SELECT LETTERS AND PRESS SEARCH";
        keyboardIndex_ = 0;
    }

    void updateSearch(uint32_t pressed) {
        if (!searchResults_.empty()) {
            if (pressed & ORBIS_PAD_BUTTON_LEFT) item_ = std::max(0, item_ - 1);
            if (pressed & ORBIS_PAD_BUTTON_RIGHT)
                item_ = std::min(item_ + 1, static_cast<int>(searchResults_.size()) - 1);
            if (pressed & ORBIS_PAD_BUTTON_CROSS)
                openDetails(searchResults_[item_], Search);
            if (pressed & ORBIS_PAD_BUTTON_UP) searchResults_.clear();
            return;
        }
        if (pressed & ORBIS_PAD_BUTTON_LEFT) keyboardIndex_ = std::max(0, keyboardIndex_ - 1);
        if (pressed & ORBIS_PAD_BUTTON_RIGHT) keyboardIndex_ = std::min(39, keyboardIndex_ + 1);
        if (pressed & ORBIS_PAD_BUTTON_UP) keyboardIndex_ = std::max(0, keyboardIndex_ - 10);
        if (pressed & ORBIS_PAD_BUTTON_DOWN) keyboardIndex_ = std::min(39, keyboardIndex_ + 10);
        if (pressed & ORBIS_PAD_BUTTON_TRIANGLE) searchType_ = (searchType_ + 1) % 3;
        if (!(pressed & ORBIS_PAD_BUTTON_CROSS)) return;
        static const char *keys[] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};
        int row = keyboardIndex_ / 10;
        int col = keyboardIndex_ % 10;
        int length = strlen(keys[row]);
        if (col < length) {
            query_.push_back(keys[row][col]);
            return;
        }
        if (keyboardIndex_ >= 30 && col >= 7 && col <= 9) {
            if (col == 7) query_.push_back(' ');
            else if (col == 8 && !query_.empty()) query_.pop_back();
            else if (col == 9) runSearch();
            return;
        }
        if (keyboardIndex_ == 39) runSearch();
    }

    void runSearch() {
        if (query_.empty()) { status_ = "ENTER A SEARCH TERM"; return; }
        status_ = "SEARCHING TMDB";
        std::string type = searchType_ == 1 ? "movie" : searchType_ == 2 ? "tv" : "multi";
        searchResults_.clear();
        std::lock_guard<std::mutex> apiLock(apiMutex_);
        if (api_.search(query_, type, searchResults_)) status_ = "SEARCH RESULTS";
        else status_ = api_.error();
        item_ = 0;
    }

    void moveRight() {
        if (screen_ == Home && !rows_.empty() && !rows_[row_].items.empty())
            item_ = std::min(item_ + 1, static_cast<int>(rows_[row_].items.size()) - 1);
        else if (screen_ == Favorites && !favorites_.empty())
            item_ = std::min(item_ + 1, static_cast<int>(favorites_.size()) - 1);
        else if (screen_ == Search && !searchResults_.empty())
            item_ = std::min(item_ + 1, static_cast<int>(searchResults_.size()) - 1);
    }

    void activate() {
        if (screen_ == Home && !rows_.empty() && !rows_[row_].items.empty())
            openDetails(rows_[row_].items[item_], Home);
        else if (screen_ == Favorites && !favorites_.empty())
            openDetails(favorites_[item_], Favorites);
        else if (screen_ == Search && !searchResults_.empty())
            openDetails(searchResults_[item_], Search);
    }

    void openDetails(const TMDBItem &item, Screen previous) {
        selected_ = item;
        detail_ = item;
        previousScreen_ = previous;
        screen_ = Details;
        {
            std::lock_guard<std::mutex> apiLock(apiMutex_);
            if (!api_.details(item.type, item.id, detail_)) status_ = api_.error();
        }
        queueImage(detail_.backdrop.empty() ? detail_.poster : detail_.backdrop,
                   !detail_.backdrop.empty());
    }

    bool isFavorite(const TMDBItem &item) const {
        for (const TMDBItem &saved : favorites_)
            if (saved.id == item.id && saved.type == item.type) return true;
        return false;
    }

    void toggleFavorite() {
        auto found = std::find_if(favorites_.begin(), favorites_.end(), [this](const TMDBItem &item) {
            return item.id == selected_.id && item.type == selected_.type;
        });
        if (found == favorites_.end()) favorites_.push_back(detail_);
        else favorites_.erase(found);
    }
};

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    scene = new Scene2D(W, H, 4);
    if (!scene->Init(0xC000000, 2)) {
        printf("ORBIT: video initialization failed\n");
        for (;;) sleep(1);
    }

    OrbitApp app;
    app.start();
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_USER_SERVICE);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_PAD);
    OrbisUserServiceInitializeParams userParams = {ORBIS_KERNEL_PRIO_FIFO_LOWEST};
    sceUserServiceInitialize(&userParams);
    int32_t userId = ORBIS_USER_SERVICE_USER_ID_INVALID;
    sceUserServiceGetInitialUser(&userId);
    int padHandle = -1;
    if (scePadInit() == 0 && userId >= 0)
        padHandle = scePadOpen(userId, ORBIS_PAD_PORT_TYPE_STANDARD, 0, nullptr);

    uint32_t previousButtons = 0;
    bool wasConnected = false;
    for (int frame = 0;; ++frame) {
        if (padHandle >= 0) {
            OrbisPadData data;
            if (scePadReadState(padHandle, &data) == 0 && data.connected) {
                uint32_t pressed = data.buttons & ~previousButtons;
                previousButtons = data.buttons;
                wasConnected = true;
                if (pressed) app.update(pressed);
            } else if (wasConnected) {
                previousButtons = 0;
                wasConnected = false;
            }
        }
        app.draw();
        scene->SubmitFlip(frame);
        scene->FrameWait(frame);
        scene->FrameBufferSwap();
    }
    return 0;
}

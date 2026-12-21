#include <stdio.h>
#include <stdint.h>
#include <sstream>
#include <string.h>
#include <unistd.h>
#include <graphics.h>
#include <orbis/Pad.h>
#include <orbis/Sysmodule.h>
#include <orbis/UserService.h>

#include "orbit_api.h"

static const int W = 1920, H = 1080;
static Scene2D *scene = nullptr;
std::stringstream debugLogStream;

static Color rgb(uint8_t r, uint8_t g, uint8_t b) { return {r,g,b}; }

static void rect(int x,int y,int w,int h,Color c) {
    scene->DrawRectangle(x,y,w,h,c);
}

/* Tiny 5x7 uppercase bitmap font: deliberately self-contained. */
static const uint8_t FONT[][7] = {
 {14,17,17,31,17,17,17}, // A
 {30,17,17,30,17,17,30}, // B
 {14,17,16,16,16,17,14}, // C
 {30,17,17,17,17,17,30}, // D
 {31,16,16,30,16,16,31}, // E
 {31,16,16,30,16,16,16}, // F
 {14,17,16,23,17,17,15}, // G
 {17,17,17,31,17,17,17}, // H
 {14,4,4,4,4,4,14},      // I
 {7,2,2,2,18,18,12},     // J
 {17,18,20,24,20,18,17}, // K
 {16,16,16,16,16,16,31}, // L
 {17,27,21,21,17,17,17}, // M
 {17,25,21,19,17,17,17}, // N
 {14,17,17,17,17,17,14}, // O
 {30,17,17,30,16,16,16}, // P
 {14,17,17,17,21,18,13}, // Q
 {30,17,17,30,20,18,17}, // R
 {15,16,16,14,1,1,30},   // S
 {31,4,4,4,4,4,4},       // T
 {17,17,17,17,17,17,14}, // U
 {17,17,17,17,17,10,4},  // V
 {17,17,17,21,21,21,10}, // W
 {17,17,10,4,10,17,17},  // X
 {17,17,10,4,4,4,4},     // Y
 {31,1,2,4,8,16,31}      // Z
};
static const uint8_t DIGITS[][7] = {
 {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14},
 {14,17,1,2,4,8,31}, {30,1,1,14,1,1,30},
 {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
 {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8},
 {14,17,17,14,17,17,14}, {14,17,17,15,1,1,14}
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
    else if (ch == '=') { output[2]=31; output[4]=31; }
    else return false;
    return true;
}

static void text5(const char *s,int x,int y,int scale,Color c) {
    for (; *s; ++s, x += 6*scale) {
        char ch=*s;
        if(ch>='a' && ch<='z') ch-=32;
        if(ch==' ') continue;
        uint8_t g[7];
        if (!glyph(ch, g)) continue;
        for(int yy=0;yy<7;yy++)
            for(int xx=0;xx<5;xx++)
                if(g[yy] & (1<<(4-xx)))
                    rect(x+xx*scale,y+yy*scale,scale,scale,c);
    }
}
static void card(int x,int y,int w,int h,int seed) {
    rect(x+8,y+12,w,h,rgb(5,8,15));
    rect(x,y,w,h,rgb(22+seed*2,34+seed,53+seed*2));
    rect(x,y,w,h/2,rgb(30+seed*3,57+seed*2,83+seed*3));
    rect(x+18,y+h-34,w-36,5,rgb(86,112,143));
    rect(x+18,y+h-20,w/2,4,rgb(52,76,105));
}
static void draw(const OrbitApi &api) {
    scene->FrameBufferFill(rgb(7,11,20));

    // Soft top glow and hero panel.
    rect(0,0,W,8,rgb(28,125,210));
    rect(95,58,1720,440,rgb(12,23,39));
    rect(95,58,1720,3,rgb(32,93,145));
    rect(95,495,1720,3,rgb(19,42,67));

    // Right-side glass navigation rail.
    rect(1760,35,105,1010,rgb(17,27,43));
    rect(1760,35,3,1010,rgb(35,88,133));
    rect(1780,75,65,65,rgb(27,115,185));
    text5("O",1798,94,4,rgb(240,248,255));
    rect(1780,210,65,65,rgb(30,105,170));
    rect(1780,325,65,65,rgb(25,43,64));
    rect(1780,440,65,65,rgb(25,43,64));
    rect(1794,230,36,5,rgb(210,232,255));
    rect(1794,345,36,5,rgb(110,145,178));
    rect(1794,460,36,5,rgb(110,145,178));

    // Hero typography and action buttons.
    text5("ORBIT",145,105,8,rgb(235,245,255));
    const std::string &hero = api.remoteTitle().empty()
        ? std::string("ORBIT CLOUD") : api.remoteTitle();
    text5(hero.c_str(),148,190,3,rgb(111,177,226));
    text5(api.message().c_str(),145,270,2,rgb(214,228,244));
    if (api.state() == OrbitApi::ActivationPending) {
        text5("ENTER THIS CODE ON:",145,320,2,rgb(153,181,209));
        text5(api.userCode().c_str(),145,354,5,rgb(255,255,255));
        text5(api.verificationUrl().c_str(),145,425,1,rgb(111,177,226));
    } else if (api.state() == OrbitApi::Offline || api.state() == OrbitApi::Failed) {
        text5("PRESS X TO RETRY",145,340,2,rgb(111,177,226));
        text5("OPTIONS TO UNLINK DEVICE",145,380,2,rgb(153,181,209));
    } else if (api.state() == OrbitApi::Activated) {
        if (!api.announcement().empty()) {
            text5(api.announcement().c_str(),145,305,2,rgb(255,196,96));
        }
        text5("MOVIES FROM ORBIT CLOUD",145,330,2,rgb(153,181,209));
        for (size_t i = 0; i < api.movieTitles().size() && i < 4; ++i) {
            text5(api.movieTitles()[i].c_str(),145,365 + static_cast<int>(i) * 24,
                  2,rgb(225,236,247));
        }
    }
    rect(145,380,190,54,rgb(24,121,198));
    rect(350,380,150,54,rgb(35,51,72));
    text5("PLAY",185,399,3,rgb(255,255,255));
    text5("INFO",390,399,3,rgb(225,236,247));

    // Content cards are populated from the Cloud response when available.
    text5("TRENDING MOVIES",130,540,3,rgb(226,237,249));
    for (int i = 0; i < 6; ++i) {
        int x = 130 + i * 250;
        card(x,590,220,300,i + 1);
        if (static_cast<size_t>(i) < api.movieTitles().size()) {
            text5(api.movieTitles()[i].c_str(),x + 12,840,1,rgb(245,247,255));
        }
    }
    text5("TRENDING SERIES",130,940,3,rgb(153,181,209));
    for (size_t i = 0; i < api.seriesTitles().size() && i < 4; ++i) {
        text5(api.seriesTitles()[i].c_str(),130 + static_cast<int>(i) * 430,
              990,1,rgb(204,218,237));
    }
}
int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    scene = new Scene2D(W,H,4);
    if(!scene->Init(0xC000000,2)) {
        printf("ORBIT: video initialization failed\n");
        for(;;) sleep(1);
    }

    OrbitApi api;
    api.initialize();

    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_USER_SERVICE);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_PAD);
    OrbisUserServiceInitializeParams userParams = {ORBIS_KERNEL_PRIO_FIFO_LOWEST};
    sceUserServiceInitialize(&userParams);
    int32_t userId = ORBIS_USER_SERVICE_USER_ID_INVALID;
    sceUserServiceGetInitialUser(&userId);
    int padHandle = -1;
    if (scePadInit() == 0 && userId >= 0) {
        padHandle = scePadOpen(userId, ORBIS_PAD_PORT_TYPE_STANDARD, 0, nullptr);
    }
    uint32_t previousButtons = 0;
    bool wasConnected = false;
    for(int frame=0;;frame++) {
        api.tick();
        if (padHandle >= 0) {
            OrbisPadData padData;
            if (scePadReadState(padHandle, &padData) == 0 && padData.connected) {
                uint32_t pressed = padData.buttons & ~previousButtons;
                previousButtons = padData.buttons;
                wasConnected = true;
                if (pressed & ORBIS_PAD_BUTTON_CROSS) {
                    if (api.state() == OrbitApi::Offline || api.state() == OrbitApi::Failed) {
                        api.retry();
                    }
                }
                if ((pressed & ORBIS_PAD_BUTTON_OPTIONS) &&
                    api.state() == OrbitApi::Activated) {
                    api.revoke();
                }
            } else if (wasConnected) {
                previousButtons = 0;
                wasConnected = false;
            }
        }

        draw(api);
        scene->SubmitFlip(frame);
        scene->FrameWait(frame);
        scene->FrameBufferSwap();
    }
    return 0;
}

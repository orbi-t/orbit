#include <stdio.h>
#include <stdint.h>
#include <sstream>
#include <string.h>
#include <unistd.h>
#include <graphics.h>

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
static void text5(const char *s,int x,int y,int scale,Color c) {
    for (; *s; ++s, x += 6*scale) {
        char ch=*s;
        if(ch>='a' && ch<='z') ch-=32;
        if(ch==' ') continue;
        if(ch<'A' || ch>'Z') continue;
        const uint8_t *g=FONT[ch-'A'];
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
static void draw() {
    scene->FrameBufferFill(rgb(7,11,20));

    // Soft top glow and hero panel.
    rect(0,0,W,8,rgb(28,125,210));
    rect(95,58,1720,440,rgb(12,23,39));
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
    text5("MOVIES",148,190,3,rgb(111,177,226));
    rect(145,270,430,5,rgb(46,94,137));
    rect(145,290,330,5,rgb(36,70,105));
    rect(145,310,370,5,rgb(36,70,105));
    rect(145,380,190,54,rgb(24,121,198));
    rect(350,380,150,54,rgb(35,51,72));
    text5("PLAY",185,399,3,rgb(255,255,255));
    text5("INFO",390,399,3,rgb(225,236,247));

    // Content rows.
    text5("TRENDING",130,540,4,rgb(226,237,249));
    card(130,590,220,300,1); card(380,590,220,300,3);
    card(630,590,220,300,5); card(880,590,220,300,2);
    card(1130,590,220,300,4); card(1380,590,220,300,6);
    text5("POPULAR MOVIES",130,940,3,rgb(153,181,209));
    rect(130,990,300,5,rgb(38,66,94));
    rect(450,990,220,5,rgb(38,66,94));
    rect(690,990,260,5,rgb(38,66,94));
}
int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    scene = new Scene2D(W,H,4);
    if(!scene->Init(0xC000000,2)) {
        printf("ORBIT: video initialization failed\n");
        for(;;) sleep(1);
    }
    for(int frame=0;;frame++) {
        draw();
        scene->SubmitFlip(frame);
        scene->FrameWait(frame);
        scene->FrameBufferSwap();
    }
    return 0;
}

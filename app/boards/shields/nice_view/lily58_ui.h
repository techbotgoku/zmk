/* Portable portrait nice!view compositor. Call from the display thread.
 * The caller owns a 68 x 160 monochrome canvas. Pass a pixel writer with
 * white=true for lit pixels, false for black. Render the left artwork first.
 * Use the actual zero-based active profile, including when USB is selected.
 * This file does not select profiles or change pairing data. */
#ifndef LILY58_UI_H
#define LILY58_UI_H
#include <stdbool.h>
#include <stdint.h>
typedef void (*l58_pixel)(void *, int, int, bool);
typedef struct { void *ctx; l58_pixel put; } l58_screen;
typedef struct { int start, end; uint32_t epoch; uint8_t count; } l58_slide;

static inline void l58_box(l58_screen s,int x,int y,int w,int h,bool white) {
    for(int j=y;j<y+h && j<160;j++)
        for(int i=x;i<x+w && i<68;i++)
            if(i>=0 && j>=0) s.put(s.ctx,i,j,white);
}
static inline int l58_pos(const l58_slide *a,uint32_t now) {
    uint32_t dt=now-a->epoch;
    if(dt>=240) return a->end;
    int t=(int)dt*256/240;
    int ease=t*t*(768-2*t)/65536;
    return a->start+(a->end-a->start)*ease/256;
}
/* Zero-initialise the slide once. Repeated updates for the same slot do
 * not restart the motion. Positions are measured in 1/256 of a slot. */
static inline void l58_select(l58_slide *a,int index,int count,uint32_t now) {
    if(count<1 || count>9 || index<0 || index>=count) return;
    int cycle=count*256, goal=index*256;
    if(a->count!=count) {
        *a=(l58_slide){goal,goal,now,(uint8_t)count};
        return;
    }
    if((a->end%cycle+cycle)%cycle==goal) return;
    int here=(l58_pos(a,now)%cycle+cycle)%cycle;
    if(goal-here>cycle/2) goal-=cycle;
    if(here-goal>cycle/2) goal+=cycle;
    *a=(l58_slide){here,goal,now,(uint8_t)count};
}
static inline void l58_glyph(l58_screen s,int x,int y,int code,int scale,int clip) {
    static const uint8_t rows[][5]={
        {7,5,5,5,7},{2,6,2,2,7},{7,1,7,4,7},{7,1,7,1,7},{5,5,7,1,1},
        {7,4,7,1,7},{7,4,7,5,7},{7,1,2,2,2},{7,5,7,5,7},{7,5,7,1,7},
        {5,5,5,7,5},{7,5,7,4,4},{5,7,7,5,5},{5,1,2,4,5}
    };
    for(int j=0;j<5;j++) for(int i=0;i<3;i++) {
        int left=x+i*scale;
        if(!(rows[code][j] & (4>>i)) || left+scale<=clip) continue;
        int edge=left<clip?clip:left;
        l58_box(s,edge,y+j*scale,left+scale-edge,scale,true);
    }
}
static inline void l58_number(l58_screen s,int centre,int y,int n,int scale) {
    int digits=n>=100?3:n>=10?2:1;
    int x=centre+(digits*4-7)*scale/2;
    do { l58_glyph(s,x,y,n%10,scale,0); x-=4*scale; n/=10; } while(n);
}
// DejaVu Sans Bold digits, hand-sized for the portrait footer.
static inline void l58_digit(l58_screen s,int cx,int baseline,int n,int size,int clip) {
    static const uint8_t d6[10][9] = {
        {30,30,51,51,51,51,51,30,30},
        {15,15,12,12,12,12,12,63,63},
        {31,63,48,48,24,12,6,63,63},
        {31,63,48,24,30,56,48,63,31},
        {24,28,28,26,27,27,63,24,24},
        {31,31,3,31,63,48,48,63,31},
        {28,30,3,31,63,51,51,62,30},
        {63,63,56,24,24,12,12,6,6},
        {30,63,51,30,30,51,51,63,30},
        {30,31,51,51,63,62,48,30,14},
    };
    static const uint8_t d8[10][12] = {
        {60,126,102,231,231,231,231,231,231,102,126,60},
        {31,31,29,24,24,24,24,24,24,60,255,255},
        {62,127,243,224,224,112,120,60,30,15,255,255},
        {62,127,240,224,112,60,124,224,224,225,127,63},
        {112,120,120,124,118,118,115,115,255,255,112,112},
        {127,127,7,7,63,127,224,224,224,241,127,62},
        {120,126,14,7,63,127,231,231,231,230,126,60},
        {255,255,224,96,112,48,56,56,24,28,12,14},
        {60,126,231,231,102,62,126,231,231,231,127,60},
        {60,126,103,231,231,231,254,252,224,112,126,62},
    };
    static const uint16_t d11[10][17] = {
        {248,508,1022,910,911,1935,1935,1927,1927,1927,1935,1935,911,910,1022,508,248},
        {124,127,127,123,112,112,112,112,112,112,112,112,112,112,2047,2047,2047},
        {252,511,1023,1987,1920,1920,1920,960,992,496,248,124,62,31,2047,2047,2047},
        {254,1022,1022,1984,1920,896,960,508,508,1016,1920,1920,1920,1985,1023,511,254},
        {480,480,496,504,504,476,460,462,454,455,455,2047,2047,2047,448,448,448},
        {1022,1022,1022,14,14,46,510,1022,1006,1920,1920,1920,1920,1987,1023,511,254},
        {1008,1016,1020,30,14,15,511,1023,1023,1935,1935,1807,1935,1934,1022,508,248},
        {2047,2047,2047,1984,960,960,448,480,480,224,240,112,120,120,56,60,60},
        {248,1022,1022,1935,1935,911,990,508,508,990,1935,1927,1935,1935,1023,1022,252},
        {248,508,1022,911,1935,1935,1935,1935,2046,2046,2044,1920,896,960,510,510,126},
    };
    int w=size==0?6:size==1?8:11, h=size==0?9:size==1?12:17;
    for (int y=0;y<h;y++) {
        unsigned row = size==0?d6[n][y]:size==1?d8[n][y]:d11[n][y];
        for (int i=0;i<w;i++) {
            int x=cx-w/2+i;
            if(x>=clip && x<68 && (row & (1u<<i))) s.put(s.ctx,x,baseline-h+y,true);
        }
    }
}
static inline void l58_battery(l58_screen s, unsigned battery) {
    if(battery>100) battery=100;
    l58_box(s,47,4,16,10,true); l58_box(s,46,5,18,8,true);
    l58_box(s,47,5,16,8,false); l58_box(s,65,7,1,4,true);
    l58_box(s,48,6,(battery*14+50)/100,6,true);
    l58_number(s,33,6,battery,1); l58_glyph(s,40,6,13,1,0);
}

static inline void l58_left(l58_screen s,l58_slide *a,uint32_t now,
                            int index,int count,unsigned wpm,unsigned battery,bool linked) {
    l58_select(a,index,count,now);
    l58_box(s,0,0,68,18,false);
    l58_box(s,0,128,68,32,false);
    l58_battery(s,battery);
    l58_box(s,8,2,1,13,true);
    for(int i=0;i<=3;i++) {
        l58_box(s,8+i,2+i,1,1,true); l58_box(s,8+i,14-i,1,1,true);
        l58_box(s,5+i,5+i,1,1,true); l58_box(s,5+i,11-i,1,1,true);
        l58_box(s,8+i,8+i,1,1,true); l58_box(s,8+i,8-i,1,1,true);
    }
    l58_box(s,15,7,3,3,true);
    if(!linked) l58_box(s,16,8,1,1,false);
    wpm=wpm>999?999:wpm;
    if(wpm>99) {
        for(int j=2;j>=0;--j) {
            l58_digit(s,5+7*j,146,wpm%10,0,0);
            wpm/=10;
        }
    } else {
        if(wpm>=10) l58_digit(s,8,146,wpm/10,1,0);
        l58_digit(s,wpm>=10?17:12,146,wpm%10,1,0);
    }
    l58_box(s,24,136,1,17,true);
    for(int i=0;i<3;i++) l58_glyph(s,6+5*i,149,10+i,1,0);
    if(!a->count) return;
    int pos=l58_pos(a,now), base=pos/256;
    for(int i=base-2;i<=base+2;i++) {
        int d=i*256-pos, dist=d<0?-d:d;
        if(dist>352 || (a->count==1 && d)) continue;
        int lift=dist<256?256-dist:0;
        int digit=(i%a->count+a->count)%a->count+1;
        // Keep both neighbours visible and let the slide finish before blinking.
        if (!linked && d == 0 && digit == index + 1 &&
            ((now - a->epoch) / 500U) % 2U) continue;
        l58_digit(s,47+d/17,154-6*lift/256,digit,lift>184?2:lift>72?1:0,26);
    }
    l58_box(s,44,152,6,2,true);
}
/* Provide a source pixel callback for the supplied artwork and #goku card.
 * Pre-render each frame once outside this callback. Time is elapsed ms.
 * The uncompressed title is visible for exactly 2000 ms per cycle. */
typedef bool (*l58_source)(void *ctx,bool title,int x,int y);
static inline void l58_right(l58_screen s,uint32_t elapsed,l58_source read,void *ctx) {
    int t=elapsed%6400, d=t-3940, e=t-6220;
    if(d<0) d=-d;
    if(e<0) e=-e;
    if(e<d) d=e;
    int h=d>=140?160:160*d*(280-d)/19600, top=(160-h)/2;
    bool title=t>=3940 && t<6220;
    for(int y=0;y<160;y++) {
        int src=(y>=top && y<top+h)?(y-top)*160/h:-1;
        for(int x=0;x<68;x++) s.put(s.ctx,x,y,src>=0 && read(ctx,title,x,src));
    }
}
#endif

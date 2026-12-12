#include "JellyCam.h"
#include "usb_descriptors.h"
#include "sine_table.h"
#include "coverage_table.h"
#include <string.h>

// Coordinates Q8, sine/rotation Q14. Preserves the original floating-point geometry and segment counts.
#define PI_Q14 51472
#define TAU_Q14 102944
typedef struct { int x, y; } Point;
static int minimum(int a,int b) { return a<b?a:b; }
static int maximum(int a,int b) { return a>b?a:b; }
static int floor8(int x) { return x>=0?x/256:-((-x+255)/256); }
static int ceil8(int x) { return -floor8(-x); }
static int sn(int a) {
  a%=TAU_Q14;
  if(a<0) a+=TAU_Q14;
  int phase=(int)((int64_t)a*65536/TAU_Q14);
  int i=phase>>6, f=phase&63;
  return sine_table[i]+(sine_table[i+1]-sine_table[i])*f/64;
}
static int cs(int a) { return sn(a+PI_Q14/2); }
// Rate in hundredths of radians/second; 64 bits keep long uptimes safe.
static int phase(uint32_t ms,int rate) {
  return (int)(((int64_t)ms*rate*16384/100000)%TAU_Q14);
}
static Point transform(int x,int y,int cx,int cy,int c,int s) {
  return (Point){cx+(c*x-s*y)/16384,cy+(s*x+c*y)/16384};
}
static void blend(uint8_t *buf,int x,int y,int target,int alpha) {
  if((unsigned)x>=FRAME_WIDTH || (unsigned)y>=FRAME_HEIGHT) return;
  uint8_t *v=buf+2*(y*FRAME_WIDTH+x);
  *v=(uint8_t)((*v*(256-alpha)+target*alpha+128)/256);
}
static void line(uint8_t *buf,Point a,Point b,int target,const uint8_t *coverage) {
  int x0=maximum(0,floor8(minimum(a.x,b.x)-256));
  int x1=minimum(FRAME_WIDTH-1,ceil8(maximum(a.x,b.x)+256));
  int y0=maximum(0,floor8(minimum(a.y,b.y)-256));
  int y1=minimum(FRAME_HEIGHT-1,ceil8(maximum(a.y,b.y)+256));
  int dx=b.x-a.x,dy=b.y-a.y,len=dx*dx+dy*dy;
  for(int y=y0;y<=y1;y++) for(int x=x0;x<=x1;x++) {
    int ex=x*256-a.x,ey=y*256-a.y;
    int dot=ex*dx+ey*dy;
    if(dot>=len) { ex-=dx; ey-=dy; }
    else if(dot>0) {
      // Projection only divides when the closest point lies inside the segment.
      ex-=dx*dot/len; ey-=dy*dot/len;
    }
    unsigned squared=(unsigned)(ex*ex+ey*ey)>>8;
    if(squared<256 && coverage[squared]) blend(buf,x,y,target,coverage[squared]);
  }
}

void JellyCam_render(uint8_t *buffer,uint32_t elapsed_ms) {
  // Write Y0 U Y1 V four bytes at a time, retaining the validated YUY2 mode.
  for(int i=0;i<FRAME_BYTES;i+=4) {
    buffer[i]=buffer[i+2]=16;
    buffer[i+1]=buffer[i+3]=128;
  }
  uint32_t seed=0x5ea12345;
  for(int i=0;i<12;i++) {
    seed=1664525u*seed+1013904223u;
    int x=(int)((uint64_t)(seed>>8)*160*256/16777216);
    seed=1664525u*seed+1013904223u;
    int y=(int)((uint64_t)(seed>>8)*120*256/16777216);
    seed=1664525u*seed+1013904223u;
    // Q16 pixels per second: 60 * random(0.01,0.04).
    int speed=39322+(int)((uint64_t)(seed>>8)*117965/16777216);
    y=(y+(int)((uint64_t)elapsed_ms*speed/256000%(120*256)))%(120*256);
    blend(buffer,x/256+8,y/256+12,89,256);
  }
  int cx=88*256+9*256*sn(phase(elapsed_ms,32))/16384;
  int cy=48*256+5*256*sn(phase(elapsed_ms,85))/16384;
  int angle=983*sn(phase(elapsed_ms,40))/16384;
  int c=cs(angle),s=sn(angle),pulse=sn(phase(elapsed_ms,170));
  int r=19*256+512*pulse/16384,b=14*256-384*pulse/16384;
  static const int rates[9]={131,147,136,153,125,143,133,150,139};
  static const int scales[9]={96,125,103,98,130,105,94,122,101};
  // 3*sqrt(1-u*u), Q8, and (48-9*u*u), Q8.
  static const int roots[9]={0,508,665,744,768,744,665,508,0};
  static const int lengths[9]={9984,10992,11712,12144,12288,12144,11712,10992,9984};
  for(int i=0;i<9;i++) {
    int base=(i-4)*r*9/40;
    int length=lengths[i]*scales[i]/100;
    int wave=phase(elapsed_ms,rates[i]);
    Point prev={0,0};
    for(int j=0;j<=60;j++) {
      int a=7*16384*j/60-wave+i*7373;
      int x=base+7*256*j*sn(a)/(60*16384);
      int y=roots[i]+j*length/60;
      Point p=transform(x,y,cx,cy,c,s);
      if(j) line(buffer,prev,p,235,tentacle_coverage);
      prev=p;
    }
  }
  Point bell[128]; int n=0;
  int min_y=FRAME_HEIGHT*256,max_y=0;
  for(int half=0;half<2;half++) for(int i=0;i<=63;i++) {
    int a=half?PI_Q14*i/63:PI_Q14+PI_Q14*i/63;
    Point p=transform(r*cs(a)/16384,(half?768:b)*sn(a)/16384,cx,cy,c,s);
    bell[n++]=p; min_y=minimum(min_y,p.y); max_y=maximum(max_y,p.y);
  }
  // Visit only rows occupied by the bell, rather than all 144 screen rows.
  for(int y=maximum(0,ceil8(min_y));y<=minimum(FRAME_HEIGHT-1,floor8(max_y));y++) {
    int lo=FRAME_WIDTH*256,hi=-256,py=y*256;
    for(int i=0;i<n;i++) {
      Point a=bell[i],z=bell[(i+1)%n];
      if((a.y<=py && z.y>py)||(z.y<=py && a.y>py)) {
        int x=a.x+(py-a.y)*(z.x-a.x)/(z.y-a.y);
        lo=minimum(lo,x); hi=maximum(hi,x);
      }
    }
    for(int x=ceil8(lo);x<=floor8(hi);x++) blend(buffer,x,y,235,14);
  }
  for(int i=0;i<n;i++) line(buffer,bell[i],bell[(i+1)%n],205,bell_coverage);
}

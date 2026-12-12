#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "scroll.h"
#include "usb_descriptors.h"
static unsigned char a[FRAME_BYTES], b[FRAME_BYTES], volume[65536];
int main(void) {
  extern const uint8_t message_fs[65536];
  assert(scroll_load(message_fs));
  scroll_render(a, 0);
  for (unsigned i=0;i<FRAME_BYTES;i++) assert(a[i] == ((i&1)?128:16));
  scroll_render(a, 2000);
  scroll_render(b, 2100);
  assert(memcmp(a,b,sizeof(a)));
  /* Host metadata corruption must preserve the last valid display. */
  memcpy(volume,message_fs,sizeof(volume));
  volume[510]=0;
  assert(!scroll_load(volume));
  scroll_render(b,2000);
  assert(!memcmp(a,b,sizeof(a)));
  memcpy(volume,message_fs,sizeof(volume));
  volume[1052]=1; volume[1053]=4; /* Oversized file, 1025 bytes. */
  assert(!scroll_load(volume));
  memcpy(volume,message_fs,sizeof(volume));
  volume[1052]=0; volume[1053]=4; /* 1024 bytes with a cyclic chain. */
  volume[515]=2; volume[516]&=0xf0;
  assert(!scroll_load(volume));
  /* A legitimate fragmented two-cluster file. */
  memset(volume+1536,'A',512);
  memset(volume+2560,'B',512);
  volume[515]=4; volume[516]&=0xf0; /* cluster 2 -> cluster 4 */
  volume[518]=0xff; volume[519]|=0x0f; /* cluster 4 -> EOC */
  assert(scroll_load(volume));
  assert(scroll_load(message_fs));
  unsigned lit=0;
  for (unsigned i=0;i<FRAME_BYTES;i++) {
    if (i&1) assert(a[i]==128);
    else { assert(a[i]==16 || a[i]==235); lit+=a[i]==235; }
  }
  assert(lit>100);
  for (unsigned t=0;t<1000000;t+=97) scroll_render(b,t);
  scroll_render(b, 0xffffffffu);
  FILE *f=fopen("build/scroll-preview.pgm","wb");
  assert(f); fprintf(f,"P5\n176 144\n255\n");
  for(unsigned i=0;i<FRAME_BYTES;i+=2) fputc(a[i], f);
  fclose(f);
  puts("PASS: blank start, visible text, moving frames, neutral chroma, clipping, wrap and long uptime");
}

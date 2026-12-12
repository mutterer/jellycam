#include "scroll.h"
#include "font.h"
#include "usb_descriptors.h"
#include <stddef.h>
#include <string.h>
#ifdef PICO_ON_DEVICE
#include "pico/mutex.h"
auto_init_mutex(message_mutex);
#define message_lock() mutex_enter_blocking(&message_mutex)
#define message_unlock() mutex_exit(&message_mutex)
#else
#define message_lock() ((void)0)
#define message_unlock() ((void)0)
#endif

static char message[1025] = "HELLO FROM PICOCAM!";
static size_t message_length = sizeof("HELLO FROM PICOCAM!")-1;
static uint16_t le16(const uint8_t *p) { return p[0] | ((uint16_t)p[1] << 8); }
static uint32_t le32(const uint8_t *p) { return le16(p) | ((uint32_t)le16(p+2) << 16); }

/* The host owns FAT metadata. Read only a complete, bounded snapshot; keep
   the last good message during temporary-file/rename saves or partial writes. */
bool scroll_load(const uint8_t *fs) {
  char candidate[1025];
  if (le16(fs+11) != 512 || fs[13] != 1 || le16(fs+14) != 1 ||
      fs[16] != 1 || le16(fs+17) != 16 || le16(fs+22) != 1 ||
      le16(fs+19) != 128 || le16(fs+510) != 0xaa55) return false;
  for (unsigned entry = 1024; entry < 1536; entry += 32) {
    if (memcmp(fs+entry, "MESSAGE TXT", 11) || (fs[entry+11] & 0x18)) continue;
    uint32_t remaining = le32(fs+entry+28);
    uint16_t cluster = le16(fs+entry+26);
    size_t used = 0;
    uint8_t visited[127] = {0};
    if (remaining > sizeof(candidate)-1) return false;
    while (remaining) {
      if (cluster < 2 || cluster > 126 || visited[cluster]) return false;
      visited[cluster] = 1;
      size_t count = remaining > 512 ? 512 : remaining;
      memcpy(candidate+used, fs+(cluster+1)*512, count);
      used += count;
      remaining -= count;
      unsigned offset = 512 + cluster*3/2;
      uint16_t pair = le16(fs+offset);
      cluster = cluster & 1 ? pair >> 4 : pair & 0xfff;
    }
    for (size_t i = 0; i < used; ++i) {
      unsigned char c = (unsigned char)candidate[i];
      if (c == '\r' || c == '\n' || c == '\t') candidate[i] = ' ';
      else if (c < 32 || c > 126) return false;
    }
    candidate[used] = 0;
    if (!used) strcpy(candidate, "(EMPTY MESSAGE)");
    message_lock();
    strcpy(message, candidate);
    message_length = strlen(message);
    message_unlock();
    return true;
  }
  return false;
}

static const uint8_t *glyph(char ch) {
  if (ch >= 'a' && ch <= 'z') ch -= 'a'-'A';
  if (ch == ' ') return NULL;
  const char *found = strchr(font_chars, ch);
  return font[found ? (size_t)(found-font_chars) : 37];
}

void scroll_render(uint8_t *buffer, uint32_t elapsed_ms) {
  // Hold the mutex only for a short snapshot copy, never while rendering.
  char text[1025];
  size_t length;
  message_lock();
  length = message_length;
  memcpy(text, message, length+1);
  message_unlock();
  for (unsigned i = 0; i < FRAME_BYTES; i += 4) {
    buffer[i] = buffer[i+2] = 16;
    buffer[i+1] = buffer[i+3] = 128;
  }
  /* 3x pixels, 18px advance, 30px/s. Start offscreen, leave a full-screen
     gap between repeats. uint64_t avoids a multiply overflow after 39 hours. */
  const int scale = 3, advance = 18, top = (FRAME_HEIGHT-7*scale)/2;
  uint32_t cycle = (uint32_t)length*advance + FRAME_WIDTH;
  int origin = FRAME_WIDTH - (int)(((uint64_t)elapsed_ms*30/1000) % cycle);
  for (size_t i = 0; i < length; ++i) {
    int left = origin + (int)i*advance;
    if (left <= -5*scale || left >= FRAME_WIDTH) continue;
    const uint8_t *rows = glyph(text[i]);
    if (!rows) continue;
    for (int y = 0; y < 7; ++y) for (int x = 0; x < 5; ++x) {
      if (!(rows[y] & (1u << (4-x)))) continue;
      for (int dy = 0; dy < scale; ++dy) for (int dx = 0; dx < scale; ++dx) {
        int px = left+x*scale+dx;
        if (px >= 0 && px < FRAME_WIDTH)
          buffer[((top+y*scale+dy)*FRAME_WIDTH+px)*2] = 235;
      }
    }
  }
}

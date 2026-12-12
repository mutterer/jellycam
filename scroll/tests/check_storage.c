/* Exercise the real MSC callbacks with simulated flash and USB stream state. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/storage.c"
uint8_t mock_flash[2*1024*1024];
static bool streaming, locked_out;
void multicore_lockout_start_blocking(void) { assert(!locked_out); locked_out=true; }
void multicore_lockout_end_blocking(void) { assert(locked_out); locked_out=false; }
static unsigned erases, programs, reloads;
static uint32_t now;
uint32_t get_absolute_time(void) { return now; }
bool tud_video_n_streaming(uint_fast8_t c, uint_fast8_t s) { (void)c; (void)s; return streaming; }
bool tud_msc_set_sense(uint8_t l, uint8_t k, uint8_t a, uint8_t q) {
  (void)l; (void)k; (void)a; (void)q; return true;
}
bool scroll_load(const uint8_t *fs) { assert(fs == disk); ++reloads; return true; }
void flash_range_erase(uint32_t offset, size_t count) {
  assert(!streaming && locked_out); assert(offset >= DISK_OFFSET); assert(offset+count<=sizeof(mock_flash));
  memset(mock_flash+offset,0xff,count); ++erases;
}
void flash_range_program(uint32_t offset, const uint8_t *data, size_t count) {
  assert(!streaming && locked_out); assert(offset >= DISK_OFFSET); assert(offset+count<=sizeof(mock_flash));
  memcpy(mock_flash+offset,data,count); ++programs;
}
int main(void) {
  memset(mock_flash,0xff,sizeof(mock_flash)); storage_init();
  streaming=true; now=2000; storage_task();
  assert(erases==0 && dirty);
  uint8_t text[]="LIVE EDIT";
  assert(tud_msc_write10_cb(0,3,0,text,sizeof(text))==sizeof(text));
  now=4000; storage_task(); assert(reloads==1 && erases==0);
  uint8_t sync[16]={0x35};
  assert(tud_msc_scsi_cb(0,sync,NULL,0)==-1);
  assert(!tud_msc_start_stop_cb(0,0,false,true));
  assert(!ejected && dirty && erases==0);
  streaming=false;
  assert(tud_msc_scsi_cb(0,sync,NULL,0)==0);
  assert(!dirty && erases>0 && erases==programs);
  assert(!memcmp(mock_flash+DISK_OFFSET,disk,DISK_BYTES));
  unsigned saved_erases=erases;
  storage_init(); assert(!dirty);
  assert(!memcmp(disk+1536,text,sizeof(text)));
  assert(tud_msc_write10_cb(0,3,0,text,sizeof(text))==sizeof(text));
  now=6000; storage_task(); assert(erases==saved_erases);
  assert(tud_msc_read10_cb(0,128,0,text,1)==-1);
  assert(tud_msc_write10_cb(0,127,511,text,2)==-1);
  assert(tud_msc_start_stop_cb(0,0,false,true)); assert(ejected);
  puts("PASS: no flash writes during video (background/sync/eject), live reload, persistence, duplicate writes, bounds");
}

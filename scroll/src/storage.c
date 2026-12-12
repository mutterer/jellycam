#include "storage.h"
#include "scroll.h"
#include "tusb.h"
#include "pico/stdlib.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "pico/multicore.h"
#include <string.h>

#define DISK_BYTES 65536u
#define DISK_OFFSET (2u*1024u*1024u-DISK_BYTES)
extern const uint8_t message_fs[DISK_BYTES];
static uint8_t disk[DISK_BYTES] __attribute__((aligned(4)));
static uint16_t dirty;
static uint32_t last_write;
static bool changed, ejected;

const uint8_t *storage_data(void) { return disk; }

void storage_init(void) {
  const uint8_t *saved = (const uint8_t *)(XIP_BASE+DISK_OFFSET);
  /* Never format an existing host volume automatically. Only an erased
     boot sector means first use. Firmware updates preserve this region. */
  bool erased = true;
  for (unsigned i=0; i<512; ++i) if (saved[i] != 0xff) erased = false;
  memcpy(disk, erased ? message_fs : saved, DISK_BYTES);
  dirty = erased ? 0xffff : 0;
  last_write = to_ms_since_boot(get_absolute_time());
}

static void flush_sector(unsigned sector) {
  uint32_t offset = sector*FLASH_SECTOR_SIZE;
  if (memcmp((const void *)(XIP_BASE+DISK_OFFSET+offset), disk+offset, FLASH_SECTOR_SIZE)) {
    // Park the renderer in RAM before XIP is unavailable. Only called when
    // video is inactive; USB must stay responsive throughout active streaming.
    multicore_lockout_start_blocking();
    uint32_t irq = save_and_disable_interrupts();
    flash_range_erase(DISK_OFFSET+offset, FLASH_SECTOR_SIZE);
    flash_range_program(DISK_OFFSET+offset, disk+offset, FLASH_SECTOR_SIZE);
    restore_interrupts(irq);
    multicore_lockout_end_blocking();
  }
  dirty &= ~(1u << sector);
}

static bool flush_all(uint8_t lun) {
  // Erasing flash masks USB interrupts for longer than an isochronous packet
  // interval. Never do this during video, including host sync/eject callbacks.
  if (dirty && tud_video_n_streaming(0, 0)) {
    tud_msc_set_sense(lun, SCSI_SENSE_NOT_READY, 0x04, 0x07);
    return false; // operation in progress; host must retry after video stops
  }
  for (unsigned i=0;i<16;++i) if (dirty & (1u<<i)) flush_sector(i);
  return true;
}

void storage_task(void) {
  if ((uint32_t)(to_ms_since_boot(get_absolute_time())-last_write) < 1500) return;
  if (changed) { scroll_load(disk); changed = false; }
  // Live text reload is safe; physical flash writes must wait for video to stop.
  if (tud_video_n_streaming(0, 0)) return;
  /* One sector per loop lets USB run between flash operations. */
  for (unsigned i=0;i<16;++i) if (dirty & (1u<<i)) { flush_sector(i); break; }
}

void tud_msc_inquiry_cb(uint8_t lun, uint8_t vendor[8], uint8_t product[16], uint8_t rev[4]) {
  (void)lun;
  memcpy(vendor,"PicoCam  ",8); memcpy(product,"Message Drive   ",16); memcpy(rev,"1.0 ",4);
}
bool tud_msc_test_unit_ready_cb(uint8_t lun) {
  if (ejected) tud_msc_set_sense(lun, SCSI_SENSE_NOT_READY, 0x3a, 0);
  return !ejected;
}
void tud_msc_capacity_cb(uint8_t lun, uint32_t *count, uint16_t *size) {
  (void)lun; *count = DISK_BYTES/512; *size = 512;
}
bool tud_msc_is_writable_cb(uint8_t lun) { (void)lun; return !ejected; }
bool tud_msc_start_stop_cb(uint8_t lun, uint8_t power, bool start, bool load_eject) {
  (void)power;
  if (!start) {
    scroll_load(disk); changed = false;
    if (!flush_all(lun)) return false;
  }
  if (load_eject) ejected = !start;
  return true;
}
static bool valid_range(uint32_t lba, uint32_t offset, uint32_t size) {
  return lba < DISK_BYTES/512 && offset < 512 && size <= DISK_BYTES-(lba*512+offset);
}
int32_t tud_msc_read10_cb(uint8_t lun, uint32_t lba, uint32_t offset, void *buffer, uint32_t size) {
  if (ejected || !valid_range(lba,offset,size)) {
    tud_msc_set_sense(lun,SCSI_SENSE_ILLEGAL_REQUEST,0x21,0); return -1;
  }
  memcpy(buffer,disk+lba*512+offset,size); return (int32_t)size;
}
int32_t tud_msc_write10_cb(uint8_t lun, uint32_t lba, uint32_t offset, uint8_t *buffer, uint32_t size) {
  if (ejected || !valid_range(lba,offset,size)) {
    tud_msc_set_sense(lun,SCSI_SENSE_ILLEGAL_REQUEST,0x21,0); return -1;
  }
  uint32_t begin = lba*512+offset;
  if (size && memcmp(disk+begin,buffer,size)) {
    memcpy(disk+begin,buffer,size);
    for (unsigned i=begin/4096;i<=(begin+size-1)/4096;++i) dirty |= 1u<<i;
    changed = true; last_write = to_ms_since_boot(get_absolute_time());
  }
  return (int32_t)size;
}
int32_t tud_msc_scsi_cb(uint8_t lun, uint8_t const command[16], void *buffer, uint16_t size) {
  (void)buffer; (void)size;
  switch(command[0]) {
    case 0x35: /* SYNCHRONIZE CACHE: commit before acknowledging. */
      scroll_load(disk); changed = false;
      return flush_all(lun) ? 0 : -1;
    case 0x1e: /* PREVENT/ALLOW MEDIUM REMOVAL */ return 0;
    default: tud_msc_set_sense(lun,SCSI_SENSE_ILLEGAL_REQUEST,0x20,0); return -1;
  }
}

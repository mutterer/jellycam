"""Exercise the actual USB scheduling code with a fake host and renderer."""
from pathlib import Path
import subprocess
import tempfile

source = Path('jelly/src/main.c').read_text()
transport = source[source.index('static unsigned frame_num'):source.index('// Blinking Task')]
transport = transport[:transport.rfind('//--------------------------------------------------------------------+')]
preamble = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "usb_descriptors.h"
#define CFG_TUSB_OS 0
#define OPT_OS_FREERTOS 1
#define VIDEO_ERROR_NONE 0
#define __dmb() ((void)0)
#define tight_loop_contents() ((void)0)
typedef struct { uint32_t dwFrameInterval; } video_probe_and_commit_control_t;
static unsigned now, submissions;
static bool streaming = true, owned;
static uint8_t snapshot[FRAME_BYTES];
static uint32_t tusb_time_millis_api(void) { return now; }
static bool tud_video_n_streaming(unsigned a, unsigned b) { return streaming; }
static bool tud_video_n_frame_xfer(unsigned a, unsigned b, void *p, unsigned n) {
  assert(!owned); assert(n == FRAME_BYTES);
  memcpy(snapshot,p,n); owned=true; submissions++; return true;
}
static void JellyCam_render(uint8_t *p, uint32_t ms) { (void)p; (void)ms; }
'''
tests = r'''
static void release(void) {
  assert(owned);
  assert(!memcmp(snapshot,frame_buffer,FRAME_BYTES));
  owned=false;
  tud_video_frame_xfer_complete_cb(0,0);
}
int main(void) {
  video_buffer_init();
  for(unsigned i=0;i<FRAME_BYTES;i+=2) {
    assert(frame_buffer[i]==16 && frame_buffer[i+1]==128);
  }
  video_task(0); assert(submissions==1); release();
  now=99; video_task(0); assert(submissions==1);
  now=100; video_task(0); assert(submissions==2); // repeat when renderer is late
  memset(rendered_frame,42,FRAME_BYTES); scene_ready=true;
  now=200; video_task(0); assert(submissions==2 && scene_ready);
  assert(!memcmp(snapshot,frame_buffer,FRAME_BYTES)); // no copy during transfer
  release(); video_task(0); assert(submissions==3 && !scene_ready);
  assert(frame_buffer[0]==42); release();
  now=1000; video_task(0); assert(submissions==4); release();
  video_task(0); assert(submissions==4); // no catch-up burst
  now=1099; video_task(0); assert(submissions==4);
  now=1100; video_task(0); assert(submissions==5); release();
  streaming=false; video_task(0);
  streaming=true; video_task(0); assert(submissions==6); release();
  return 0;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp)/'transport.c'
    path.write_text(preamble+transport+tests)
    exe = str(Path(tmp)/'check')
    subprocess.run(['cc','-std=c99','-Ijelly/src',str(path),'-o',exe],check=True)
    subprocess.run([exe],check=True)
print('PASS: initialized YUY2, late renderer repeats, immutable USB ownership, cadence and restart')

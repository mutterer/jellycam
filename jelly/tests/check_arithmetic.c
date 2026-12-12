#include "JellyCam.h"
#include "usb_descriptors.h"
#include <stdint.h>
static uint8_t frame[FRAME_BYTES];
int main(void) {
  for(uint32_t i=0;i<2000;i++) JellyCam_render(frame,i*2147483u);
  return 0;
}

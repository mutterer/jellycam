#pragma once
#include <stdint.h>
extern uint8_t mock_flash[2*1024*1024];
#define XIP_BASE ((uintptr_t)mock_flash)
uint32_t get_absolute_time(void);
static inline uint32_t to_ms_since_boot(uint32_t time) { return time; }

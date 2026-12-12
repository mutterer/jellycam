#pragma once
#include <stdint.h>
#include <stdbool.h>
bool scroll_load(const uint8_t *fs);
void scroll_render(uint8_t *buffer, uint32_t elapsed_ms);

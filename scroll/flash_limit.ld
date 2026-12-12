/* Reserve the last 64 KiB of a standard 2 MiB Pico for the host filesystem. */
SECTIONS { .storage_guard : { } }
INSERT AFTER .flash_end;
ASSERT(__flash_binary_end <= 0x101f0000, "ScrollCam overlaps message filesystem")

"""Build a standard 64 KiB FAT12 volume, embedded verbatim in Pico flash."""
import pathlib
import struct
import sys


def make_image(message):
    if len(message) > 1024 or any(c not in b'\t\r\n' and not 32 <= c <= 126 for c in message):
        raise ValueError('MESSAGE.TXT must contain at most 1024 bytes of printable ASCII or whitespace')
    image = bytearray(128 * 512)
    image[:3] = b'\xeb\x3c\x90'
    image[3:11] = b'PICOCAM '
    struct.pack_into('<HBHBHHBHHHII', image, 11, 512, 1, 1, 1, 16, 128, 0xF8, 1, 1, 1, 0, 0)
    image[38] = 0x29
    image[43:54] = b'PICOTEXT   '
    image[54:62] = b'FAT12   '
    image[510:512] = b'\x55\xaa'
    image[512:515] = b'\xf8\xff\xff'
    count = max(1, (len(message) + 511) // 512)
    for cluster in range(2, 2 + count):
        value = cluster + 1 if cluster < 1 + count else 0xfff
        offset = 512 + cluster * 3 // 2
        pair = int.from_bytes(image[offset:offset+2], 'little')
        pair = (pair & 0x000f) | (value << 4) if cluster & 1 else (pair & 0xf000) | value
        image[offset:offset+2] = pair.to_bytes(2, 'little')
    image[1024:1035] = b'MESSAGE TXT'
    image[1035] = 0x20
    image[1056:1067] = b'PICOTEXT   '
    image[1067] = 0x08
    struct.pack_into('<H', image, 1050, 2)
    struct.pack_into('<I', image, 1052, len(message))
    image[1536:1536+len(message)] = message
    return image


if __name__ == '__main__':
    image = make_image(pathlib.Path(sys.argv[1]).read_bytes())
    destination = pathlib.Path(sys.argv[2])
    destination.mkdir(parents=True, exist_ok=True)
    (destination / 'message.fat').write_bytes(image)
    (destination / 'message_fs.c').write_text('#include <stdint.h>\nconst uint8_t message_fs[65536] = {\n' + '\n'.join(','.join(str(b) for b in image[i:i+32]) + ',' for i in range(0, len(image), 32)) + '\n};\n')

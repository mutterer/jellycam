"""Compare the actual compiled UVC descriptors against the JellyCam build."""
from pathlib import Path
import subprocess
import sys

build = Path(sys.argv[1] if len(sys.argv) > 1 else 'build')
nm = sys.argv[2] if len(sys.argv) > 2 else 'tools/arm-gnu-toolchain-13.2.Rel1-x86_64-arm-none-eabi/bin/arm-none-eabi-nm'


def configuration(target):
    symbols = subprocess.check_output([nm, '-S', str(build / (target + '.elf'))], text=True)
    symbol = next(line.split() for line in symbols.splitlines() if line.endswith(' desc_fs_configuration'))
    offset, size = int(symbol[0], 16) - 0x10000000, int(symbol[1], 16)
    return (build / (target + '.bin')).read_bytes()[offset:offset+size]


JellyCam, text = configuration('JellyCam'), configuration('ScrollCam')
assert len(text) == len(JellyCam) + 23  # MSC interface + two bulk endpoints
assert JellyCam[9:] == text[9:len(JellyCam)], 'Video descriptors differ'
assert text[4] == 3 and JellyCam[4] == 2  # number of USB interfaces
print('PASS: compiled video descriptors are byte-identical to JellyCam (YUY2, 176x144, 10 fps, intervals and endpoint)')

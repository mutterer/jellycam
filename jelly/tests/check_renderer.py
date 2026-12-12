"""Host renderer checks and compiled USB descriptor comparison. Run from repo root."""
import ctypes
from pathlib import Path
import subprocess
import runpy
import tempfile

with tempfile.TemporaryDirectory() as tmp:
    lib = str(Path(tmp) / 'jelly.so')
    subprocess.run(['cc', '-shared', '-fPIC', '-O2', '-Wall', '-Wextra', '-Werror',
                    '-Ijelly/src', 'jelly/src/JellyCam.c',
                    '-lm', '-o', lib], check=True)
    render = ctypes.CDLL(lib).JellyCam_render
    render.argtypes = [ctypes.POINTER(ctypes.c_uint8), ctypes.c_uint32]
    size = 176 * 144 * 2
    frames = []
    for t in (0, 1000, 5000, 60000, 0xffffffff):
        data = (ctypes.c_uint8 * (size + 32))(*([0xa5] * (size + 32)))
        render(ctypes.cast(ctypes.byref(data, 16), ctypes.POINTER(ctypes.c_uint8)), t)
        assert bytes(data[:16]) == bytes([0xa5]*16)
        assert bytes(data[-16:]) == bytes([0xa5]*16)
        frame = bytes(data[16:-16])
        assert set(frame[1::2]) == {128}, 'Chroma must stay neutral'
        assert min(frame[::2]) == 16 and max(frame[::2]) <= 235
        assert sum(v > 16 for v in frame[::2]) > 200
        frames.append(frame)
    assert len(set(frames)) == len(frames), 'Animation must move'
    render(data, 0)
    assert bytes(data[:size]) == frames[0], 'Rendering must follow elapsed time'
    Path('screenshots/JellyCam/renderer-preview.pgm').write_bytes(
        b'P5\n176 144\n255\n' + frames[1][::2])

# Read actual descriptor bytes out of each built firmware, as the existing check does.
checks = runpy.run_path('scroll/tests/check_video_mode.py')
assert checks['configuration']('JellyCam')[4] == 2
print('PASS: JellyCam renderer bounds, YUY2, motion, and identical compiled UVC descriptors')

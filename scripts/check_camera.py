"""Capture JellyCam frames and verify that the scene moves (requires OpenCV)."""
import argparse
import time
from pathlib import Path

import cv2
import numpy as np


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("device", help="Video node, for example /dev/video2")
    parser.add_argument("--output", default="build/capture")
    parser.add_argument("--frames", type=int, default=40)
    parser.add_argument("--width", type=int, default=176)
    parser.add_argument("--height", type=int, default=144)
    parser.add_argument("--fps", type=float, default=10)
    parser.add_argument("--format", default="YUYV", choices=["YUYV"])
    args = parser.parse_args()
    if args.frames < 2:
        parser.error("--frames must be at least 2")
    out = Path(args.output)
    out.mkdir(parents=True, exist_ok=True)
    camera = cv2.VideoCapture(args.device, cv2.CAP_V4L2)
    try:
        if not camera.isOpened():
            raise RuntimeError(f"Cannot open {args.device}")
        camera.set(cv2.CAP_PROP_FOURCC, cv2.VideoWriter_fourcc(*args.format))
        camera.set(cv2.CAP_PROP_FRAME_WIDTH, args.width)
        camera.set(cv2.CAP_PROP_FRAME_HEIGHT, args.height)
        camera.set(cv2.CAP_PROP_FPS, args.fps)
        frames = []
        start = time.monotonic()
        for i in range(args.frames):
            ok, frame = camera.read()
            if not ok:
                raise RuntimeError(f"Capture failed at frame {i}")
            if frame.shape[:2] != (args.height, args.width):
                raise RuntimeError(f"Unexpected frame shape: {frame.shape}")
            frames.append(frame)
        elapsed = time.monotonic() - start
        change = float(np.abs(frames[-1].astype(float) - frames[0]).mean())
        if change < 0.1:
            raise RuntimeError("Frames did not change")
        cv2.imwrite(str(out / "first.png"), frames[0])
        cv2.imwrite(str(out / "last.png"), frames[-1])
        cv2.imwrite(str(out / "motion.png"), np.hstack([frames[0], frames[len(frames)//2], frames[-1]]))
        print(f"Captured {len(frames)} frames in {elapsed:.2f}s; "
              f"fps={len(frames)/elapsed:.2f}; "
              f"size={frames[0].shape[1]}x{frames[0].shape[0]}; "
              f"mean pixel change={change:.2f}")
        print(f"Images saved to {out}")
    finally:
        camera.release()


if __name__ == "__main__":
    main()

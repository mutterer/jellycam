"""Test real JellyCam capture in an isolated headless Chrome profile.

Requires websocket-client. Grants camera permission only in this temporary
test profile; selects JellyCam by name and never requests microphone access.
"""
import json
from pathlib import Path
import subprocess
import tempfile
import time
import urllib.request

import websocket


def main():
    with tempfile.TemporaryDirectory(prefix="JellyCam-browser-") as directory:
        root = Path(directory)
        page = root / "check.html"
        page.write_text("<!doctype html><title>JellyCam capture check</title>")
        browser = subprocess.Popen([
            "google-chrome", "--headless=new", "--remote-debugging-port=0",
            f"--user-data-dir={directory}", "--use-fake-ui-for-media-stream",
            "--no-first-run", "--no-default-browser-check",
            "--disable-background-networking", page.as_uri(),
        ], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        connection = None
        try:
            deadline = time.monotonic() + 15
            port_file = root / "DevToolsActivePort"
            while not port_file.exists():
                if browser.poll() is not None or time.monotonic() > deadline:
                    raise RuntimeError("Chrome debugging endpoint did not start")
                time.sleep(0.1)
            port = int(port_file.read_text().splitlines()[0])
            with urllib.request.urlopen(f"http://127.0.0.1:{port}/json/list") as response:
                tabs = json.load(response)
            tab = next(t for t in tabs if t.get("type") == "page")
            connection = websocket.create_connection(
                tab["webSocketDebuggerUrl"], timeout=25, suppress_origin=True)
            # Permission is needed before device labels are exposed. This only
            # affects the temporary test profile and opens no camera by itself.
            connection.send(json.dumps({"id": 0, "method": "Browser.grantPermissions",
                "params": {"permissions": ["videoCapture"]}}))
            while True:
                permission = json.loads(connection.recv())
                if permission.get("id") == 0:
                    if "error" in permission:
                        raise RuntimeError(json.dumps(permission["error"]))
                    break
            expression = """(async () => {
              const devices = await navigator.mediaDevices.enumerateDevices();
              const camera = devices.find(d => d.kind === 'videoinput' &&
                (d.label.includes('JellyCam') || d.label.includes('ScrollCam') ||
                 d.label.includes('PicoCam') || d.label === 'UVC Control'));
              if (!camera) throw Error('JellyCam was not enumerated: ' + JSON.stringify(devices.filter(d => d.kind === 'videoinput').map(d => d.label)));
              const stream = await navigator.mediaDevices.getUserMedia({
                audio: false, video: {deviceId: {exact: camera.deviceId}}
              });
              try {
                const track = stream.getVideoTracks()[0];
                const video = document.createElement('video');
                video.muted = true; video.srcObject = stream;
                document.body.appendChild(video);
                await video.play();
                await new Promise(r => setTimeout(r, 2000));
                const settings = track.getSettings();
                const frames = video.getVideoPlaybackQuality().totalVideoFrames;
                if (!frames || !video.videoWidth) throw Error('No video frames');
                return {width: settings.width, height: settings.height,
                  frameRate: settings.frameRate, frames, state: track.readyState};
              } finally { stream.getTracks().forEach(t => t.stop()); }
            })()"""
            connection.send(json.dumps({"id": 1, "method": "Runtime.evaluate",
                "params": {"expression": expression, "awaitPromise": True,
                           "returnByValue": True}}))
            while True:
                message = json.loads(connection.recv())
                if message.get("id") == 1:
                    result = message["result"]
                    if "exceptionDetails" in result:
                        raise RuntimeError(json.dumps(result["exceptionDetails"]))
                    print(json.dumps(result["result"].get("value"), indent=2))
                    break
        finally:
            if connection:
                connection.close()
            browser.terminate()
            try:
                browser.wait(timeout=5)
            except subprocess.TimeoutExpired:
                browser.kill()
                browser.wait()
            time.sleep(0.5)  # Allow Chrome child processes to finish profile writes.


if __name__ == "__main__":
    main()

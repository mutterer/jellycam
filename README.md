# JellyCam

Portable animated USB webcams for a Raspberry Pi Pico (RP2040), without a camera sensor
or host-side frame generator. Both demos use **QCIF (176 × 144), 10 fps, packed YUY2**
(YUYV in Linux tools), with rendering on core 1 and USB handling on core 0.

## Why JellyCam?

The webcam tile is dramatically underused screen space. In videoconferencing,
we give each other a small rectangle, then mostly fill it with a face, a room,
or an empty placeholder. JellyCam treats that rectangle as a space for art,
language, and political expression: a tiny stage, a placard, a moving image
that can carry something worth saying.

Use it to deliver a message, support a cause, ask a question, or introduce a
little poetry into a meeting. When you turn off your live camera, an animation
or scrolling text can extend your presence—a visible trace of your voice,
position, or mood. It can say “taking a break,” “still listening,” or something
the meeting's agenda has left out.

The aim is to reclaim a little of the meeting interface for the people inside
it: to make room for expression beyond the talking head, and let a few pixels
speak on their own terms.

## Flash and use

![RP2040-Zero board connected over USB, showing the BOOT and RESET buttons](screenshots/rp2040-zero-usb.jpg)

| Demo | Ready-to-flash image | Camera name |
| --- | --- | --- |
| Swimming jellyfish | [JellyCam.uf2](firmware-images/JellyCam.uf2) | JellyCam |
| Editable scrolling text | [ScrollCam.uf2](firmware-images/ScrollCam.uf2) | JellyCam Scrolling Text |

Hold BOOTSEL while connecting the Pico, then copy the chosen UF2 to **RPI-RP2**.
The Pico restarts automatically. Select its camera name in your application;
browsers may show **UVC Control**.

![Selecting JellyCam: UVC Control as the camera in Visio](screenshots/JellyCam/visio-camera-selection.png)

To compile the firmware yourself, see [build_instructions.md](build_instructions.md).


## Swimming jellyfish demo

![JellyCam USB capture of the swimming jellyfish](screenshots/JellyCam/animation.gif)

Ten-second recording from JellyCam over USB at 176 × 144, 10 fps; displayed at 2× size.
Recorded from the optimized fixed-point firmware on 2026-12-12. This capture
contains 100 distinct images over 10 seconds, with original capture timing.

**JellyCam** ports the supplied [`sketches/JellyCam.js`](sketches/JellyCam.js):
nine waving tentacles, a translucent pulsating bell, gentle swimming and rotation,
and twelve drifting particles. The 160 × 120 scene is centered at its original
scale inside the established 176 × 144 output. Particle movement uses the
reference's per-frame speed at an assumed 60 fps; all animation follows elapsed
time independently of USB capture rate. Initial particle positions are seeded
for repeatable rendering. Thin strokes use subpixel coverage and a sine lookup
reduces software trigonometry on RP2040. The renderer now uses the fixed-point
coordinates and stroke coverage lookups.

JellyCam uses the established USB video mode and transport implementation:
uncompressed packed YUY2 (YUYV), 10 fps, neutral chroma, core 1 rendering a
staging buffer and core 0 servicing USB. Memory barriers publish completed frames;
core 0 copies them only after USB releases the previous frame. Its USB ID is
`cafe:401f`, and its camera name is **JellyCam**.

## Scrolling text demo

![ScrollCam USB capture showing the full scrolling message](screenshots/ScrollCam/full-message.gif)

Recorded from ScrollCam over USB at 176 × 144, 10 fps; displayed at 2× size.
The GIF loops through the complete message.

A separate [`scroll`](scroll/README.md) demo reads `MESSAGE.TXT` from a
writable FAT12 filesystem in Pico flash and scrolls a bit-packed pixel font.
Edit `MESSAGE.TXT` on the **PICOTEXT** USB drive to change the message live.
Close the camera before ejecting PICOTEXT so edits are saved to flash.


## Dependencies and license

Dependency versions used:

- Pico SDK 2.2.0 (`a1438dff1d38bd9c65dbd693f0e5db4b9ae91779`)
- TinyUSB (`befe85e0e07afc0c87ca78598821c461d4229bc5`)
- Arm GNU Toolchain 13.2.Rel1 (arm-none-eabi)

The firmware is based on TinyUSB's `video_capture` example and retains the
upstream MIT license notices. USB development identifiers are `cafe:401f` for JellyCam and `cafe:401e` for ScrollCam.


## JellyCam frame stability

The USB frame buffer is initialized to valid black YUY2 before enumeration.
If rendering misses a deadline, USB repeats the last complete frame; delayed
transfers skip missed deadlines rather than producing catch-up bursts. The
transport checks exercise cadence, delayed rendering, transfer ownership and
stream restart. These changes address plausible causes of the reported macOS
corruption/color flashes.

## AI use

This project was developed with assistance from OpenAI's Codex. AI contributed
to firmware implementation and optimization, animation porting, debugging, test
scripts, and documentation, guided by the project's author. The animation
reference was supplied by the author. Builds, automated checks, and captures
from a physical Pico were used to assess the results; these checks do not imply
that every feature has been verified on every platform.

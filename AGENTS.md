# Handoff: digital hair clip

You are picking up a personal hardware project. The goal is a wearable hair clip: an ESP32 with a
small screen showing moods, animations, messages and photos, controlled from a phone. Read
`README.md` for what it does and how the buttons work.

## Where things stand

Done and checked, without hardware:

- Firmware compiles with no warnings in our code for `tdisplay`, `tdisplay-s3` and `cyd`.
- Every built-in screen was rendered on a computer with the real drawing code and looked right.
- The phone page passes `tools/test_page.mjs` in headless Chrome against a simulated clip.

**Never run on a real board.** Treat everything that touches hardware as unproven: display setup,
colours, buttons, Wi-Fi, storage, battery reading, sleep and wake.

## Start here

1. **Find out which board the owner has.** They only said "a basic ESP32 with a screen". Ask for the
   name printed on it, a photo or a shop link. With it plugged in, `uvx --from platformio pio device list`
   shows the port and `uvx esptool flash-id` names the chip (ESP32, ESP32-S3, ...). The chip alone
   doesn't tell you the screen or its pins.
2. **If it isn't one of the three supported boards,** add a block to `src/boards.h` and an env to
   `platformio.ini`. Take pins from the maker's own files, not from memory.
3. **Flash it.** This replaces whatever is on the board, so check that's fine first.
   `uvx --from platformio pio run -e <env> -t upload`
4. **Work through the hardware checklist below** with the owner, who has to look at the screen.
5. **Then the physical build:** battery, case, clip. See "Put it together" in the README.

## Hardware checklist

| Check | If it's wrong |
|---|---|
| Serial prints `Hair clip ready on ...` and the screen lights up | Blank screen: wrong env or pins. Only `cyd` detects its display and prints `No display found`; the other builds say ready either way |
| Picture fills the screen, no garbage at the edges | `offset_x` / `offset_y` in `src/boards.h` |
| HANGRY is red with dark text | Red and blue swapped: `rgb_order`. Looks like a negative: `invert` |
| Both buttons: tap, and hold 1.5 s | Pins in `src/boards.h`, timing in `Button::poll` |
| Both Wi-Fi codes scan and the page opens | `drawWifiHelp` and `startWifi` in `src/main.cpp` |
| Message, colours, brightness and flip change the clip | `handleSet` |
| Drawing and photo upload, and are still there after a restart | `handleUploadData`, `handleUploadDone` |
| Hold to sleep: screen fully dark, and one press wakes it | `goToSleep` |
| Battery percentage is believable (compare with a multimeter) | `readBattery`, `batteryPercent` |

## Code map

- `src/main.cpp`: settings, display updates, Wi-Fi and web server, battery, sleep, buttons.
- `src/scene.cpp`, `src/scene.h`: all the pixel art. Plain C++ with no Arduino code, so it also runs on a computer.
- `src/boards.h`: everything that differs between boards.
- `src/index.html`: the phone page, embedded in the firmware. It can't load anything from the internet.
- `tools/`: `preview.sh` renders the screens to GIFs, `test_page.mjs` tests the phone page.

## Things that will trip you up

- The screen order in `scene.h` is also hardcoded in `index.html` (Message is 7, Drawing is 9), in
  `SCREEN_NAMES`, and in `tools/preview.sh`. Change them together.
- The drawing file format is written in `index.html` and checked in `main.cpp`. Change both.
- Keep `board_build.embed_files`. `embed_txtfiles` edits the source file during a build, and parallel
  builds once left a stray null byte in the page.
- The display is only sent cells that changed. After drawing anything else on it, set `redrawAll = true`.
- GPIO35 has no internal pull-up, and the sleep button must be an RTC pin or it can't wake the board.
- The compiler is set to C++11.

## Rules

- Before calling a change done, build every env it affects and run the matching script in `tools/`.
- Say plainly what was tested on the real board and what was only compiled.
- Battery safety: protected LiPo only, check + and - against the board before connecting, never charge
  it while it's worn.
- Don't copy the case files from sofia-kirilov/digital_hairclip into this repo. That repo has no
  licence, so link to it. Boards other than the original T-Display need a case of our own design.
- This repo is public. Keep personal details, Wi-Fi passwords and private photos out of it.

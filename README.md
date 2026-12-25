# Digital hair clip

An ESP32 with a small screen, clipped in your hair. It shows moods (hangry, fed, sleepy, happy),
animations, a scrolling message, a clock, your own pixel drawings, or a photo. You change it with
the buttons or from your phone.

**Status:** compiles for all three boards below. Not yet run on a real board.

## Boards

| `-e` name | Board | Good as a hair clip? |
|---|---|---|
| `tdisplay` | LilyGO T-Display, 1.14" 240x135 | Yes. This is the board the guide uses. |
| `tdisplay-s3` | LilyGO T-Display S3, 1.9" 320x170 | Yes, a bit bigger. |
| `cyd` | ESP32-2432S028 "Cheap Yellow Display", 2.8" | Too big and no battery measurement. Fine for trying it out. |

For another board, add a block to `src/boards.h` and an `[env:...]` to `platformio.ini`.

## Flash it

Install [uv](https://docs.astral.sh/uv/getting-started/installation/) first; it fetches everything else
(about 3 GB the first time). Plug the board in with a USB cable that carries data (many only charge),
then run this from the project folder:

```sh
uvx --from platformio pio run -e tdisplay -t upload
uvx --from platformio pio device monitor      # optional: shows startup messages
```

If the upload can't connect, hold the BOOT / GPIO0 button while you plug the board in.

## Use it

| Button | Tap | Hold |
|---|---|---|
| GPIO0 | Next screen | 1.5 s: Wi-Fi on or off |
| GPIO35 (T-Display) or GPIO14 (S3) | Previous screen | 1.5 s: sleep. Press again to wake. |

The yellow display has one usable button (BOOT): tap for next, hold 1.5 s and let go for Wi-Fi,
hold 4 s to sleep.

To use your phone, turn Wi-Fi on and scan the two codes on the clip: the first joins its Wi-Fi, the
second opens the page. Your phone will say there's no internet, which is normal. Each clip makes its
own password. Wi-Fi turns itself off after 10 minutes without use.

## Put it together

1. **Battery:** one 3.7 V LiPo cell with a built-in protection circuit and a 1.25 mm 2-pin plug. The
   common 2.0 mm JST-PH plug doesn't fit. The printed case below fits a 602540 (6 x 25 x 40 mm).
2. **Check polarity before plugging it in.** Red must go to the side marked + on the board. Plugs
   aren't wired consistently, and a reversed battery can kill the board.
3. **Case (T-Display only):** print `case_shell.stl` face down and `back_lid.stl` flat, from
   [sofia-kirilov/digital_hairclip](https://github.com/sofia-kirilov/digital_hairclip).
4. Board in first, screen facing out, then the battery behind it, then the lid.
5. Glue the flat plate of a metal snap clip to the lid. Keep glue off the hinge.

Don't charge it while you're wearing it, and stop using a battery that is swollen, dented or hot.

## Change the pictures

The animations are in `src/scene.cpp`. `tools/preview.sh` draws every screen to GIFs in `preview/`
without a board (add `320 170` for the S3 size).

## Credits

The idea is [@meshtimes](https://www.instagram.com/meshtimes/)'s. The build follows
[sofia-kirilov/digital_hairclip](https://github.com/sofia-kirilov/digital_hairclip) and
[Schematik's guide](https://www.schematik.io/blog/digital-hair-clip). The code here is new, because
the first repo doesn't include its firmware.

## Continuing with an AI agent

`AGENTS.md` has the current state, what's untested and what to do next. Claude Code loads it by itself.
For any agent, you can paste this:

> Read AGENTS.md and README.md, then help me finish this hair clip. Start by working out which ESP32
> board I have, get the firmware running on it, and go through the hardware checklist with me.

# PalmQR Card

A Palm OS app that turns a manually-entered contact into a **QR code**.
Scan it with an iPhone or Android camera and the phone offers to add the
contact (encoded as a **MECARD**, natively recognised by both platforms —
no app needed on the phone).

## Why MECARD

MECARD is the compact contact format designed for QR codes. A name + phone +
email + org fits in a small, easy-to-scan code (QR version 6–7), so it scans
reliably even on a 160×160 Palm screen. The app works on both classic
160×160 and hi-res (320×320) devices from one binary.

## Status

- Built and verified scanning on iPhone/Android (commit `af98acb`).
- Stores up to 5 contacts; tap push buttons 1–5 to switch card, then
  Generate QR for the active one. App has a QR-style launcher icon
  (`tools/make_icons.py`).
- Build with: `docker run --rm --platform linux/amd64 -v "$PWD":/work palmqr-build bash -c 'make'`
  (build the image once from `.docker/Dockerfile`).

## Layout

```
src/palmqr.c        app logic, MECARD builder, QR drawing
src/palmqr.rcp      forms / menu / alerts (PilRC)
src/palmqr_res.h    resource IDs (shared by .c and .rcp)
src/qrcodegen.[ch]  Nayuki QR encoder (MIT), capped at version 10
Makefile            prc-tools build
```

## Building (prc-tools)

Needs `m68k-palmos-gcc`, `pilrc`, `build-prc` on PATH. On Apple Silicon the
recommended route is [prc-tools-remote](https://github.com/jichu4n/prc-tools-remote)
running inside Docker (via colima):

```sh
make            # -> build/PalmQR.prc
```

## Testing

- **CloudpilotEmu** (browser Palm emulator) — load `PalmQR.prc`, test on a
  160×160 profile and a hi-res profile. Requires a Palm OS ROM.
- Real device (Sony CLIE) for final scan verification.

## Known risks / TODO

- Palm OS classic `int` is 16-bit; qrcodegen uses `long` for the risky
  penalty sums, and we cap at version 10, so values stay in range. Verify the
  generated codes actually scan during testing.
- prc-tools is an old GCC; if `<stdint.h>`/`<stdbool.h>` are missing, add a
  small compat shim before `qrcodegen.h`.
- If the single code segment exceeds 32 KB, split into multiple segments.
- v2 ideas: read from the built-in Address Book, true hi-res QR rendering for
  denser full-vCard payloads, beam/landscape display.

## Format reference

MECARD emitted:

```
MECARD:N:<name>;TEL:<phone>;EMAIL:<email>;ORG:<org>;;
```

`\ ; : ,` in field values are backslash-escaped.

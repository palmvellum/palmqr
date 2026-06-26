# PalmQR Card

A tiny **Palm OS** app that turns a contact — or any Memo Pad note — into a
**QR code** you can scan with a modern phone. Point an iPhone or Android
camera at the screen and it offers to add the contact (encoded as a
[MECARD](https://en.wikipedia.org/wiki/MeCard_(QR_code)), recognised natively
by both platforms — no app needed on the phone) or to open the note's text.

It bridges a 20-year-old organiser to a 2026 phone with nothing but the
camera: no cable, no Bluetooth, no account.

| Contacts (up to 5 cards) | Scan to add | Memo Pad → QR |
|---|---|---|
| ![Main form](docs/screen-main.png) | ![QR screen](docs/screen-qr.png) | ![Memo picker](docs/screen-memo.png) |

> Real screenshots of `build/PalmQR.prc` running on a Sony Clié PEG-N710C
> (Palm OS 4.1) in [CloudpilotEmu](https://cloudpilot-emu.github.io/). The QR on
> the middle screen is a genuine code drawn by the app — it decodes to
> `MECARD:N:Alan Chan;TEL:+85291234567;EMAIL:alan@tartvisual.com;ORG:TartVisual;;`
> and scans straight into a phone's contacts.

## Features

- **5 contact cards** — store up to five contacts; tap `1`–`5` to switch.
  Each holds Name / Phone / Email / Org and is remembered across launches.
- **Memo Pad → QR** — `Menu ▸ Memo to QR` lists your Memo Pad notes; pick one
  and its full text becomes a scannable QR to share.
- **One binary, every screen** — QR is drawn in low-res coordinates so the
  same `.prc` works on 160×160 and hi-res (320×320) devices.
- **On-screen keyboard** — `Menu ▸ Keyboard`, plus Graffiti and the silkscreen
  keyboard icon work on any field.

## Why MECARD

MECARD is the compact contact format designed for QR codes. Name + phone +
email + org fits in a small, easy-to-scan code, so it scans reliably even off
a 160×160 Palm screen. Notes are encoded as plain text. A single QR holds
roughly 270 characters (the app caps at QR version 10); longer notes prompt
you to shorten them.

## Building

The classic Palm m68k toolchain (gcc 2.95.3) no longer builds natively on a
modern Mac/Linux, so the build runs inside Docker. On Apple Silicon, Docker is
provided by [colima](https://github.com/abiosoft/colima).

```sh
# one-time: build the toolchain image (prc-tools + Palm OS SDK 5r3 + pilrc)
colima start
docker build --platform linux/amd64 -t palmqr-build -f .docker/Dockerfile .

# build PalmQR.prc
docker run --rm --platform linux/amd64 -v "$PWD":/work palmqr-build \
    bash -c 'make'
# -> build/PalmQR.prc
```

Install `build/PalmQR.prc` on a device or emulator
([CloudpilotEmu](https://cloudpilot-emu.github.io/), needs a Palm OS ROM).

The image bakes in three fixes that the modern environment needs; see
`.docker/Dockerfile` and the shims in `src/`:

- `src/palmqr_compat.h` — stops qrcodegen's `<stdbool.h>` from clashing with
  the SDK's `true`/`false`.
- `src/assert.h` — no-op shim (gcc 2.95 ships no `<assert.h>`).
- a `sed` patch to **pilrc 3.2** — its `BITMAPINFOHEADER` uses native `long`,
  which on 64-bit hosts misaligns the struct and makes pilrc reject every BMP
  as "not monochrome".

## Layout

```
src/palmqr.c          app logic: cards, MECARD builder, Memo reader, QR drawing
src/palmqr.rcp        forms / menu / alerts / icons (PilRC)
src/palmqr_res.h      resource IDs (shared by .c and .rcp)
src/qrcodegen.[ch]    Nayuki QR encoder (MIT), ported to C89, capped at v10
src/icon_*.bmp        launcher icons (generated)
tools/make_icons.py   generates the QR-style launcher icons
tools/qrdump.c        host helper: emit a QR matrix for offline checks
.docker/Dockerfile    the m68k build toolchain
Makefile              prc-tools build
```

## Credits & licence

- QR encoding: [Nayuki QR Code generator](https://www.nayuki.io/page/qr-code-generator-library) (MIT).
- Toolchain: [prc-tools-remix](https://github.com/jichu4n/prc-tools-remix),
  [PilRC](http://pilrc.sourceforge.net), Palm OS SDK.

Released under the MIT License — see [LICENSE](LICENSE).

Part of the [PalmVellum](https://github.com/palmvellum) project — keeping Palm
hardware useful in the post-cloud age.

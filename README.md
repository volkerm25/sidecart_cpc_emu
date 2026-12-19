# Amstrad CPC Emulator for the SidecarTridge Multi-device

Play Amstrad CPC games on your Atari ST. This microfirmware app turns the
[SidecarTridge Multi-device](https://docs.sidecartridge.com/sidecartridge-multidevice/)
into an Amstrad CPC 664: the cartridge's RP2040 runs the CPC, and the
Atari ST shows its picture, plays its sound on the YM2149 and lends it
keyboard and joystick. Disc images come from the cartridge's SD card.

The project is young (see [CHANGELOG.md](CHANGELOG.md)) and is in the
store's **Testing** channel. Many games run, but not all; the
[limits](#what-does-not-work-yet) below say why.

## What you need

- A SidecarTridge Multi-device with the Booster firmware and an SD card.
- An Atari ST, STE, Mega ST or Mega STE with a **colour monitor**. The
  CPC's MODE 0 and MODE 1 use the ST's low resolution, MODE 2 its medium
  resolution. The app uses only what a plain ST has, so no STE features
  are needed.
- A joystick in the ST's joystick port (port 1, not the mouse port).
- The **CPC ROMs**, which are Amstrad's and not part of this app. Take
  them from your own machine or from an installation of a CPC emulator:
  - `cpc664.rom` (32 KB): the CPC 664's operating system followed by
    BASIC 1.1. Required.
  - `amsdos.rom` (16 KB): the disc operating system. Without it the CPC
    starts, but cannot use discs.

## Installation

The app is in the Testing channel of the
[SidecarTridge Microfirmware Store](https://md-store.sidecartridge.com/?channel=test#atari-st).
To install it from the Booster:

1. Open the Booster's web page and go to **Apps**. Switch to the
   **Testing** channel, find **Amstrad CPC Emulator** and click
   **Download**.
2. Copy the ROM files to the folder `/cpc/roms` of the SD card. These
   names work too: `664.rom` for the system ROM, `amsdos_0.5.rom` for
   AMSDOS. The app creates `/cpc` and `/cpc/roms` at its first start if
   they are missing, so you can also launch it once and then copy the
   ROMs.
3. Launch **Amstrad CPC Emulator** from the Booster.

### Installing by hand

1. Download the release from
   [GitHub](https://github.com/volkerm25/sidecart_cpc_emu/releases):
   `fb38ddf9-d35d-423e-9384-b6d7be6daf43-<version>.uf2`
   and `fb38ddf9-d35d-423e-9384-b6d7be6daf43.json`.
2. Copy both to the `/apps` folder of the SD card. Name the `.uf2` file
   without the version: `fb38ddf9-d35d-423e-9384-b6d7be6daf43.uf2`.
3. Create the folder `/cpc/roms` and copy the ROM files into it, as in
   step 2 above.
4. Put the SD card back, open the Booster (its web page or its menu on the
   ST) and launch **Amstrad CPC Emulator**.

At its first start the app copies the ROMs to the cartridge's flash. After
that the CPC runs even without them on the card.

## The SD card

```
/apps/                  the app (see Installation)
/cpc/                   disc images
/cpc/Some Game.dsk
/cpc/roms/cpc664.rom    the CPC ROMs
/cpc/roms/amsdos.rom
/cpc/states/            saved games (F7), made by the app
```

**Discs:** DSK images, standard and extended (EDSK), in drive A. They are
read only: a program that writes to its disc gets the answer of a
write-protected disc.

## Using it

### The setup menu

When the ST boots with the cartridge, it shows the app's setup menu:

| Key | |
|---|---|
| **F** | Start the CPC on the ST |
| **C** | CPC status (speed, Z80, the text on the CPC's screen) |
| **S** | Settings |
| **E** | Leave to the GEM desktop |
| **X** | Back to the Booster |

The line `CPC ROMs` says which ROMs were found ("664, AMSDOS") or what is
missing. A short press on the cartridge's SELECT button restarts the app,
for instance after you have copied files to the card.

### Playing

Press **F**: the CPC 664 starts on the ST with BASIC's `Ready`. Press
**F10** for the file menu, which lists the disc images in `/cpc` by name:

| Key | |
|---|---|
| Cursor up / down | Choose |
| Cursor left / right | Page |
| **Return** | Insert the disc, reset the CPC and start the disc |
| **Space** | Insert the disc without a reset (the next disc of a game) |
| **E** | Empty drive A |
| **R** | Reset the CPC |
| **Q** | Leave the CPC and return to the desktop |
| **F10** or **Esc** | Close the menu |

The CPC pauses, and is silent, while the menu is open. **Return** types
the command that starts the disc, as you would: `RUN"` with the program
that the disc's directory suggests (`DISC` or `DISK` first, then a
`.BAS` file, a BASIC program without an extension, a `.BIN` file), or
`|CPM` for a CP/M disc. If a disc starts some other way, insert it with
**Space** and type the command yourself (`CAT` lists the disc).

### Saving and loading a game

**F7** saves the state of the running game: the whole CPC, memory and
chips, as it is at that moment. **F8** puts it back, and the game goes on
from there, for instance before a difficult part. Each game has one saved
state, a file in `/cpc/states` named after the game's disc image; the next
F7 replaces it. It survives switching off.

The game is the disc you started with **Return** in the file menu; a disc
inserted with **Space** counts as its next one. F8 puts back the disc that
was in drive A when the state was saved. To go on with a game after
switching on, start its disc with **Return** and press F8. A message at
the top of the picture says what happened.

### Keyboard

Keys map to the CPC by the labels of a German ST keyboard: the ST's
`Shift`+`8` types `(`, as printed on the key. The CPC keys the ST lacks:

| ST | CPC |
|---|---|
| Ü, Ö, Ä | `@` (Shift: `\`), `[` (Shift: `{`), `]` (Shift: `}`) |
| `~` key | `^` (Shift: `|`) |
| Esc, Undo | ESC |
| Backspace | DEL |
| Delete, Clr/Home | CLR |
| Insert, Alternate, Help | COPY |
| keypad 0-9, `.`, Enter | f0-f9, f., ENTER (the CPC's keypad, laid out the same) |
| F7, F8 | save and load the game's state |
| F10 | the file menu |

Reset the CPC as on the real one with Control+Shift+Esc.

### Joystick

The ST's joystick is the CPC's joystick 0. A mouse click also counts as
fire.

## What does not work yet

- **CPC 6128 games.** The emulated machine is a CPC 664 with 64 KB. Games
  that need 128 KB stop after their title picture or loader, as they would
  on a real 664. Among them are the 6128 versions of Magnetic Scrolls'
  adventures (The Pawn, The Guild of Thieves, Jinxter, Corruption). Look
  for a 464 or 664 version of such a game. One 16 KB page of the 6128's
  extra memory (page 6, `OUT &7F00,&C6`) is there, so a game that uses no
  other one runs, such as The Great Giana Sisters.
- **Writing to discs.** Discs are read only, so games cannot store high
  scores or saved games on them; F7 and F8 save and load any game instead.
  There is no drive B.
- **The picture** shows 200 lines of the CPC's: the usual picture area.
  Games that draw into the border (overscan) are cut. It has 16 colours
  at a time (the ST's limit; 4 in MODE 2): each frame keeps the border
  colour and the 15 most used colours, and the others show as the nearest
  of them. The CPC's 27 colours map onto the ST's palette.
- **The sound** is the CPC's AY-3-8912 on the ST's YM2149, which is the
  same chip family. The registers are passed on once a frame (50 times a
  second): music and effects play, but sampled sound (speech, digitised
  drums) does not.
- No tapes, no CPC Plus, no snapshot files (`.sna`). PAL (50 Hz) only.

## When something goes wrong

- **"CPC ROMs: no cpc664.rom in /cpc/roms" or "bad …"** in the setup
  menu: check the folder `/cpc/roms` and the file sizes (32 KB, 16 KB),
  then press SELECT.
- **A game hangs:** go back to the setup menu and press **C**. It shows
  the Z80's registers and the CPC's text screen; attach that and the
  game's name to a bug report.

## For developers

The app is built on the
[SidecarTridge microfirmware template](https://docs.sidecartridge.com/sidecartridge-multidevice/programming/).
`make release` builds the release (`dist/`), `make deploy` a release build
with the development UUID for a Booster in development mode.
`tools/host/build.sh` builds the same emulator core for a Linux PC
(`tools/host/build/cpctest`), to run a ROM, typed text and a disc image
without the hardware; `tools/host/mkdsk.py` makes a test disc.
[AGENTS.md](AGENTS.md) describes the build host,
[programming.md](programming.md) the memory shared between the ST and the
cartridge, and [docs/ARCHITEKTUR.md](docs/ARCHITEKTUR.md) (German) the
emulator's design and what was measured on the hardware.

## Credits and licence

The CPC emulation is [Caprice32](https://github.com/ColinPitrat/caprice32)
by Ulrich Doewich, in the RP2040 version of
[frank-cpc](https://github.com/rh1tech/frank-cpc). It is included
unchanged as a submodule; the app replaces its CRTC with a line-based one
of its own, and gives its disc controller one track at a time (a change
applied at build time). The firmware framework is SidecarTridge's
microfirmware template.

The source code is licensed under the GNU General Public License v3.0;
see [LICENSE](LICENSE). Amstrad's ROMs are not included.

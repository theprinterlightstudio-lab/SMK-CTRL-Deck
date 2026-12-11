# ARBI MIDI CTRL

ARBI MIDI turns an SMK-37 Elite into a MIDI controller: MIDI CTRL (knobs, faders, pads, keybed, learn, FX and PATCH
pages), three USB MIDI ports, DAW MODE (Mackie Control / HUI), FM1 REMOTE and Mouse Mode. The SMK CTRL Deck is its
Windows editor and helper. Stage 3; not tested on hardware yet.

The full description is in [`firmware/arbi_midi/README.md`](firmware/arbi_midi/README.md).

## Layout

| Path | |
| --- | --- |
| `firmware/arbi_midi/` | ARBI MIDI itself (`arbi_midi.c` is the single compilation unit) and its host test (`test/`). |
| `firmware/src/` | The shared parts it reuses unchanged: `libc.c`, `lcd.c`, `gfx.c`, `bigscreen.c`, `ota.c`, `ota_hw.c`, `usb.c` (built through a generated copy). |
| `firmware/hal/`, `firmware/loader/`, `firmware/crt0.S`, `firmware/app.ld` | The hardware layer, the update loader, start-up code and link script. |
| `tools/build_arbi_midi.py`, `build-arbi-midi.sh` | The build. It imports `tools/build.py` (toolchain runner, loader build, image checks). |
| `tools/gen_*.py`, `tools/aa_raster.py`, `assets/fonts/` | Generators for the fonts, keycaps and palettes. |
| `tools/fm1pkg_make.py`, `tools/lz4blk.py` | The `.fwsc` package. |
| `tools/fm1_install.py` | Installs a package over USB. |
| `tools/arbi-mouse-helper/` | SMK CTRL Deck (C#, Windows). |
| `docs/arbi-midi/` | The hardware test checklist, and the SFX MIDI Bridge notes the Mackie Control / HUI code follows. |

## Build

Needs the JieLi toolchain (`tools/get_toolchain.sh`), the JieLi AC79 SDK and Python 3 with Pillow; on Windows, run
it in WSL.

```sh
AC79_SDK=~/ac79 ./build-arbi-midi.sh      # -> build/arbi-midi-smk37-elite.fwsc (identity SMK-37 Elite_900)
sh firmware/arbi_midi/test/run.sh         # host test, after a build (needs gcc): 1087 checks
```

The Deck: `tools/arbi-mouse-helper/build-helper.bat` (Windows' own .NET Framework 4 compiler), then
`install-helper.bat`. `SMKCtrlDeck.exe --selftest` runs its checks.

## Install

Windows (PowerShell, in this folder; `python3` on Windows is only the Microsoft Store placeholder, so use `py`):

```powershell
py -m pip install mido python-rtmidi
py tools/fm1_install.py --info                               # the keyboard's port and identity
py tools/fm1_install.py build/arbi-midi-smk37-elite.fwsc
```

Back to stock: hold OCTAVE- + OCTAVE+ for 5 s (UBOOT) and use the manufacturer's updater. Follow
`docs/arbi-midi/HARDWARE-TEST-STAGE3.md` for the first install.

## Origin

Copied from the SMK37 tree of ARBI MPE 1 (Felucca fork), commit `fd6254c` on branch `smk37`. Built from this folder
the package is byte-identical to that tree's (sha256 `01d7a4b6…`). Some comments still name files of that tree
(ARBI MPE's `build.sh`, `SMK37.md`, `web/`); they are not needed here.

## Licence

GPL-3.0-only (`LICENSE`). `firmware/hal/fm1_adc.h` and `fm1_input.h` are MPL-2.0 (`LICENSES/MPL-2.0.txt`); the Inter
Tight font is SIL OFL 1.1 (`assets/fonts/OFL.txt`).

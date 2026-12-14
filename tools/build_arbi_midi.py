#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""ARBI MIDI (SMK-37 Elite): build the controller firmware personality.

  tools/build_arbi_midi.py [--sdk AC79_SDK]       (build-arbi-midi.sh calls it)

A separate firmware from ARBI MPE 1 SMK37 with the same toolchain, the same app.ld (the SMK app slot,
0x97400), the same update loader (firmware/loader, BOARD_SMK37, SMK-37 Elite) and the same flash map. Its unity
file is firmware/arbi_midi/arbi_midi.c. It reuses tools/build.py by importing it, unchanged: the toolchain runner,
the update loader build, the image checks and the hardware-access lint; only the paths and the app's compile step
are its own. Everything it writes goes under ../arbi-midi/, the SMK37 folder beside this repo (objects, generated
headers, its own loader copy), except the package, build/arbi-midi-smk37-elite.fwsc. The ARBI MPE build's files in
build/ are never touched.

Package identity: SMK-37 Elite_900, as ARBI MPE 1 SMK37 Elite and the stock firmware's model name, so the
installers (tools/fm1_install.py, web/fm1ota.js) and the manufacturer's updater still take the unit.

USB product string: usb.c names the SMK build "ARBI MPE 1 SMK37". This script writes a copy of firmware/src/usb.c
to ../arbi-midi/gen/am_usb.c with that string changed to "ARBI MIDI", its HAL include path, and the HID
interfaces of Mouse Mode added (USB_HID: IF 2 mouse on EP2 IN, IF 3 helper link on EP3; firmware/arbi_midi/am_hid.h),
so usb.c itself stays as it is.
"""
import importlib.util
import hashlib
import os
import re
import subprocess
import sys
from pathlib import Path

SRC = Path(__file__).resolve().parents[1]
_spec = importlib.util.spec_from_file_location("felucca_build", SRC / "tools" / "build.py")
fb = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(fb)          # tools/build.py: nothing runs on import (main() is guarded)
fm1pkg_make = fb.fm1pkg_make

FW = fb.FW
AM = FW / "arbi_midi"
OUT = SRC.parent / "arbi-midi"        # SMK37/arbi-midi, beside the repo: objects, gen, loader
GEN = OUT / "gen"

# Support MODEL environment variable for multi-variant builds
_model_env = os.environ.get("MODEL", "elite").lower()
if _model_env == "pro":
    MODEL = "SMK-37 Pro"
    MODEL_STEM = "pro"
elif _model_env == "mke":
    MODEL = "SMK-37 MKE"
    MODEL_STEM = "mke"
else:
    MODEL = "SMK-37 Elite"
    MODEL_STEM = "elite"

PKG = fb.OUT / f"arbi-midi-smk37-{MODEL_STEM}.fwsc"
STEM = "arbi-midi"

# usb.c's SMK product string, replaced in the generated copy (must be found exactly once)
USB_STR_OLD = ("static const uint8_t STR2[] = {34, 3, 'A', 0, 'R', 0, 'B', 0, 'I', 0, ' ', 0, 'M', 0, 'P', 0, 'E', 0, "
               "' ', 0, '1', 0,\n                               ' ', 0, 'S', 0, 'M', 0, 'K', 0, '3', 0, '7', 0};")
USB_STR_NEW = ("static const uint8_t STR2[] = {20, 3, 'A', 0, 'R', 0, 'B', 0, 'I', 0, ' ', 0, 'M', 0, 'I', 0, 'D', 0, "
               "'I', 0};   /* ARBI MIDI (tools/build_arbi_midi.py) */")
USB_INC_OLD = '#include "../hal/fm1_usb.h"'
USB_INC_NEW = '#include "fm1_usb.h"'
# Mouse Mode: two HID interfaces after the audio + MIDI interfaces (firmware/arbi_midi/am_hid.h, am_hid.c).
# Interfaces 0 (audio control) and 1 (MIDI, EP1) keep their numbers, endpoints and bytes; IF 2 HID mouse on EP2 IN,
# IF 3 vendor HID (the PC helper link) on EP3 IN + OUT.
USB_HID = [
    ("#define CFG_LEN_PLAIN (9 + AUD_LEN)",
     '#include "am_hid.h"                                    /* ARBI MIDI: the HID mouse (Mouse Mode) */\n'
     "#define CFG_LEN_PLAIN (9 + AUD_LEN + AM_HID_IFS_LEN)"),
    ("static const uint8_t CFG_DESC_PLAIN[] = {D_CFG(CFG_LEN_PLAIN, AUD_NIF), D_AUDIO(0)};",
     "static const uint8_t CFG_DESC_PLAIN[] = {D_CFG(CFG_LEN_PLAIN, AUD_NIF + AM_HID_NIF), D_AUDIO(0) "
     "AM_HID_IFS(AUD_NIF)};"),
    ("    case 0x0009:                                        /* SET_CONFIGURATION: 0 or 1 only */",
     "    AM_HID_SETUP_CASES(AUD_NIF)                         /* ARBI MIDI: the HID interface's requests */\n"
     "    case 0x0009:                                        /* SET_CONFIGURATION: 0 or 1 only */"),
    ("        uint32_t ep = s[4] & 0x0Fu, last = USB_CDC_ON ? 3u : 1u;",
     "        uint32_t ep = s[4] & 0x0Fu, last = USB_CDC_ON ? 3u : AM_HID_EP_LAST;   /* (EP2, EP3: the HID) */"),
    ("    fm1_usb_ep_enable(1u << 1);",
     "    fm1_usb_ep_enable(1u << 1);\n    am_hid_ep_config();                                 /* ARBI MIDI: EP2 mouse, EP3 helper link */"),
    ("        mo_r = mo_w;                                    /* nothing stale for the next host */",
     "        mo_r = mo_w;                                    /* nothing stale for the next host */\n"
     "        am_hid_reset();"),
    ("        ep1_tx();",
     "        ep1_tx();\n    if (usb.config)\n        am_hid_tx(ir);                                  /* ARBI MIDI: the HID mouse, the helper link */"),
]


# stage 2m: three USB MIDI cables (firmware/arbi_midi/am_usbmidi.h): ARBI MIDI, ARBI KEYS, ARBI MACKIE on EP1 as before;
# the port names (strings 4-6); the Mackie cable's SysEx to its own frame ring; the ring's merge kept per cable
USB_CABLES = [
    ("/* without the console (FELUCCA_CDC=0, or usb_cdc_on = 0)",
     '#include "am_usbmidi.h"                                /* ARBI MIDI: 3 cables, their names (stage 2m) */\n'
     "/* without the console (FELUCCA_CDC=0, or usb_cdc_on = 0)"),
    ("        case 2:\n            *d = STR2;\n            *l = sizeof STR2;\n            return 1;",
     "        case 2:\n            *d = STR2;\n            *l = sizeof STR2;\n            return 1;\n"
     "        AM_STR_CASES                                    /* ARBI MIDI: the 3 port names */"),
    ("        for (k = 0; k < nb; k++)\n            sysex_byte((uint8_t)(pkt >> (8u * (k + 1u))));",
     "        am_sx_cable = (uint8_t)((pkt >> 4) & 15u);      /* ARBI MIDI: the Mackie cable's SysEx: its own ring */\n"
     "        for (k = 0; k < nb; k++) {\n"
     "            if (am_sx_cable == AM_CBL_MACKIE)\n"
     "                am_mk_sx_byte((uint8_t)(pkt >> (8u * (k + 1u))));\n"
     "            else\n"
     "                sysex_byte((uint8_t)(pkt >> (8u * (k + 1u))));\n"
     "        }"),
    ("        if ((qs & 0x0Fu) != ch || qs >= 0xF0u)\n            continue;",
     "        if ((qs & 0x0Fu) != ch || qs >= 0xF0u || ((q ^ pkt) & 0xF0u))\n"
     "            continue;                                   /* (ARBI MIDI: another cable is another port) */"),
]

def gen_usb():
    """../arbi-midi/gen/am_usb.c: firmware/src/usb.c with the product string "ARBI MIDI" and the HID mouse"""
    txt = (FW / "src" / "usb.c").read_text()
    subs = [(USB_STR_OLD, USB_STR_NEW), (USB_INC_OLD, USB_INC_NEW), *USB_HID, *USB_CABLES]
    for old, _ in subs:
        if txt.count(old) != 1:
            raise SystemExit(f"build_arbi_midi: firmware/src/usb.c has changed: {old[:60]!r}... found "
                             f"{txt.count(old)} times, expected once")
    for old, new in subs:
        txt = txt.replace(old, new)
    hdr = ("/* GENERATED by tools/build_arbi_midi.py from firmware/src/usb.c: the SMK product string (\"ARBI MIDI\"),\n"
           " * the HAL include path, the HID interfaces (firmware/arbi_midi/am_hid.h) and the 3 MIDI cables\n"
           " * (am_usbmidi.h) differ. Do not edit;\n"
           " * edit usb.c (or tools/build_arbi_midi.py's USB_HID). */\n")
    (GEN / "am_usb.c").write_text(hdr + txt)


def generate():
    """the UI headers gfx.c needs (fonts, keycaps, palettes), into ../arbi-midi/gen"""
    GEN.mkdir(parents=True, exist_ok=True)
    tools = SRC / "tools"
    # Generate UI headers only if they don't already exist (from a prior build)
    font_h = GEN / "ui_fonts.h"
    font_hh = GEN / "ui_font_h.h"
    keycaps_h = GEN / "ui_keycaps.h"
    palettes_h = GEN / "ui_palettes.h"
    
    cmds = []
    if not font_h.exists():
        cmds.append([tools / "gen_aa_font.py", font_h, "--preset", "inter-tight"])
    if not font_hh.exists():
        cmds.append([tools / "gen_aa_font.py", font_hh, "--huff", "H",
                     "--face", "H=" + str(SRC / "assets" / "fonts" / "InterTight[wght].ttf") + "@700:19:32-126"])
    if not keycaps_h.exists():
        cmds.append([tools / "gen_aa_keycaps.py", keycaps_h])
    if not palettes_h.exists():
        cmds.append([tools / "gen_ui_palettes.py", palettes_h])
    
    procs = [subprocess.Popen([sys.executable, *map(str, c)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                              text=True) for c in cmds]
    failed = []
    for c, p in zip(cmds, procs):
        sys.stdout.write(p.communicate()[0])
        if p.returncode:
            failed.append(c[0].name)
    if failed:
        raise SystemExit(f"build_arbi_midi: {', '.join(failed)} failed")
    gen_usb()


def build_app():
    flags = [*fb.CFLAGS, "-DBOARD_SMK37=1", f'-DSMK_MODEL="{MODEL}"', f'-DFELUCCA_ID="{fb.PRODUCT}"',
             "-Ifirmware/hal", "-Ifirmware/src", "-Ifirmware/arbi_midi", f"-I{fb.rel_path(GEN)}"]
    fb.tc_all(("cc", "-c", FW / "crt0.S", "-o", OUT / "crt0.o"),
              ("cc", "-c", FW / "hal" / "fm1_vec.S", "-o", OUT / "fm1_vec.o"),
              ("cc", "-c", FW / "hal" / "fm1_isr.S", "-o", OUT / "fm1_isr.o"),
              ("cc", *flags, "-c", AM / "arbi_midi.c", "-o", OUT / f"{STEM}.o"))
    elf = OUT / f"{STEM}.elf"
    txt = (FW / "app.ld").read_text()          # the SMK's app slot, as tools/build.py does for BOARD=smk37
    if txt.count("LENGTH = 0x8DFBC") != 1:
        raise SystemExit("app.ld: the XIP LENGTH line was not found")
    ld = OUT / "app.ld"
    ld.write_text(txt.replace("LENGTH = 0x8DFBC", f"LENGTH = {fb.APP_SLOT:#X}".replace("0X", "0x")))
    fb.tc("pi32v2/bin/ld", "-T", ld, OUT / "crt0.o", OUT / "fm1_vec.o", OUT / "fm1_isr.o", OUT / f"{STEM}.o",
          "-o", elf)
    for sect in ("text.bin", "data.bin", "ramtext.bin"):
        (OUT / sect).unlink(missing_ok=True)
    *_, syms, dis, rt = fb.tc_all(("common/bin/objcopy", "-O", "binary", "-j", ".text", elf, OUT / "text.bin"),
                                  ("common/bin/objcopy", "-O", "binary", "-j", ".data", elf, OUT / "data.bin"),
                                  ("common/bin/objcopy", "-O", "binary", "-j", ".ram_text", elf,
                                   OUT / "ramtext.bin"),
                                  ("common/bin/objdump", "-t", elf),
                                  ("common/bin/objdump", "-d", elf),
                                  ("common/bin/objdump", "-d", "-j", ".ram_text", elf))
    (OUT / f"{STEM}.dis").write_text(dis)
    (OUT / f"{STEM}.syms").write_text(syms)

    def symv(name):
        return int(re.search(r"^([0-9a-f]+) .*\s" + name + r"$", syms, re.M).group(1), 16)
    img = bytearray((OUT / "text.bin").read_bytes())
    for sect, lname in (("ramtext.bin", "_rt_load"), ("data.bin", "_data_load")):
        load = symv(lname)
        if load % 4:
            raise SystemExit(f"{lname} {load:#x} is not word aligned")
        blob = (OUT / sect).read_bytes() if (OUT / sect).exists() else b""
        if blob:
            if load - fb.APP_XIP < len(img):
                raise SystemExit(f"{lname} overlaps the image")
            img += b"\xff" * (load - fb.APP_XIP - len(img))
            img += blob
    img += b"\xff" * (-len(img) % 4)
    (OUT / f"{STEM}.bin").write_bytes(img)
    return bytes(img), syms, dis, rt


def mmio_check_am():
    """tools/build.py's hardware-access rule (registers only in hal/) for firmware/arbi_midi too"""
    def strip(s):
        s = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), s, flags=re.S)
        return re.sub(r"//[^\n]*", "", s)
    defs = {}
    for h in sorted((FW / "hal").glob("*.h")):
        for m in re.finditer(r"^#define\s+(\w+)(?:\([^)]*\))?\s+(.*)$", strip(h.read_text()), re.M):
            defs[m.group(1)] = m.group(2)
    regs = {n for n, b in defs.items() if re.search(r"\bvolatile\b", b)}
    while True:
        more = {n for n, b in defs.items() if n not in regs and set(re.findall(r"\w+", b)) & regs}
        if not more:
            break
        regs |= more
    errors = []
    for f in sorted(AM.glob("*.[ch]")):
        for no, ln in enumerate(strip(f.read_text()).splitlines(), 1):
            where = f"{f.relative_to(FW)}:{no}"
            for rx, what in ((fb.MMIO_LIT, "register/window address"), (fb.MMIO_CAST, "volatile pointer cast"),
                             (fb.MMIO_ASM, "inline asm")):
                m = rx.search(ln)
                if m:
                    errors.append(f"{where}: {what} outside hal/ ({m.group(0).strip()})")
            used = set(re.findall(r"\b[A-Z_][A-Z0-9_]*\b", ln)) & regs
            if used:
                errors.append(f"{where}: HAL register macro {sorted(used)[0]} outside hal/")
    return errors


def main():
    import argparse
    ap = argparse.ArgumentParser()
    ap.add_argument("--sdk", type=Path, help="JieLi AC79 SDK checkout (default: $AC79_SDK)")
    a = ap.parse_args()
    # the board and model exactly as tools/build.py sets them for BOARD=smk37 MODEL=elite
    fb.BOARD = "smk37"
    fm1pkg_make.set_board("smk37")
    fb.APP_SLOT = fm1pkg_make.APP_SLOT
    fb.CPU2 = False                            # one core: no second-core code, stack or mailbox
    fb.BT = False
    fb.PRODUCT = fm1pkg_make.BOARDS["smk37"][2].replace("SMK-37 Pro", MODEL)   # SMK-37 Elite_900
    fb.BOARD_DEFS["smk37"] = [*fb.BOARD_DEFS["smk37"], f'-DSMK_MODEL="{MODEL}"']
    fb.LDR = OUT / "loader"                    # the same update loader, built into ../arbi-midi/loader
    fm1pkg_make.SDK = a.sdk
    for rel, sha in fb.SDK_SHA256.items():
        if hashlib.sha256(fm1pkg_make.sdk_file(rel)).hexdigest() != sha:
            print(f"warning: SDK {rel} differs from AC79NN_SDK_V1.2.1; the package will not match the reference")
    OUT.mkdir(parents=True, exist_ok=True)
    generate()
    ota = fb.build_loader()
    img, syms, dis, rt = build_app()
    errors, notes = fb.check(img, syms, dis, rt)
    errors += mmio_check_am()
    for n in notes:
        print("  ok   ", n)
    for e in errors:
        print("  FAIL ", e)
    if errors:
        raise SystemExit("build_arbi_midi: checks failed")
    pkg = fm1pkg_make.ufw(fm1pkg_make.flash_image(img, fm1pkg_make.KEY), ota, fb.PRODUCT)
    PKG.write_bytes(pkg)
    print(f"app      {OUT / (STEM + '.bin')}  {len(img)} B of {fb.APP_SLOT} B XIP ({fb.APP_SLOT - len(img)} B free)")
    print(f"loader   {fb.LDR / 'ota.bin'}  {len(ota)} B")
    print(f"package  {PKG}  {len(pkg)} B, identity {fb.PRODUCT}, board smk37")
    return 0


if __name__ == "__main__":
    sys.exit(main())

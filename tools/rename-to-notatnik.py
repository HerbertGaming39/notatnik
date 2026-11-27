#!/usr/bin/env python3
"""One-shot: rename Lesson OS to Notatnik and silence the live image.

Run from the repository root (or from anywhere: it finds the root itself).
It rewrites every text file with the new name, renames the Code::Blocks
project, and applies the few hand edits that a plain replacement cannot do.
"""
import os
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SELF = pathlib.Path(__file__).resolve().relative_to(ROOT).as_posix()

PAIRS = [
    ("Lesson OS", "Notatnik"),
    ("LESSON OS", "NOTATNIK"),
    ("LESSON_OS", "NOTATNIK"),
    ("lesson-os", "notatnik"),
    ("lessonos", "notatnik"),
    ("LESSONOS", "NOTATNIK"),
]

SKIP_PARTS = {".git", "build"}
SKIP_FILES = {
    ".github/workflows/release.yml",
    ".github/workflows/rename.yml",
    ".rename-now",
    SELF,
}


def edit(path, old, new):
    file = ROOT / path
    text = file.read_text()
    if text.count(old) != 1:
        raise SystemExit("%s: expected exactly one %r, found %d"
                         % (path, old[:60], text.count(old)))
    file.write_text(text.replace(old, new))


def main():
    for path in sorted(ROOT.rglob("*")):
        if not path.is_file():
            continue
        relative = path.relative_to(ROOT)
        if SKIP_PARTS & set(relative.parts) or relative.as_posix() in SKIP_FILES:
            continue
        if path.suffix in {".iso", ".o", ".png", ".gz", ".deb", ".apk"}:
            continue
        try:
            text = path.read_text()
        except (UnicodeDecodeError, OSError):
            continue
        new = text
        for old, replacement in PAIRS:
            new = new.replace(old, replacement)
        if new != text:
            path.write_text(new)

    os.rename(ROOT / "lesson-os.cbp", ROOT / "notatnik.cbp")

    edit("src/version.h", '#define NOTATNIK_VERSION "2.0.0"',
         '#define NOTATNIK_VERSION "2.1.0"')

    edit("src/main.c",
         '    fprintf(out, "  notatnik            start writing\\n");\n'
         '    fprintf(out, "  notatnik --status   battery, AC, thermal and fan report\\n");\n'
         '    fprintf(out, "  notatnik --update   check GitHub for a newer release\\n");\n'
         '    fprintf(out, "  notatnik --version  print the version\\n");\n'
         '    fprintf(out, "  notatnik --help     this text\\n\\n");',
         '    fprintf(out, "  notatnik           start writing\\n");\n'
         '    fprintf(out, "  notatnik --status  battery, AC, thermal and fan report\\n");\n'
         '    fprintf(out, "  notatnik --update  check GitHub for a newer release\\n");\n'
         '    fprintf(out, "  notatnik --version print the version\\n");\n'
         '    fprintf(out, "  notatnik --help    this text\\n\\n");')

    edit("lessons/witaj.txt", "Witaj w Notatnik", "Witaj w Notatniku")

    edit("CHANGELOG.md", "# Changelog\n\n## 2.0.0",
         "# Changelog\n\n## 2.1.0\n\n"
         "- The program and the whole project are now called **Notatnik**; the old\n"
         "  \"Lesson OS\" name is gone everywhere (window, ISO label, binary, folders and\n"
         "  GitHub repository).\n"
         "- The live image is silent: it carries no audio modules, loads no sound card\n"
         "  driver, and the PC speaker and console bell are disabled at boot. Nothing in\n"
         "  the program ever plays a sound.\n"
         "- Texts, the `lessons/` folder and the auto-naming from the first words are\n"
         "  unchanged. A stick labelled `NOTATNIK` saves your work between boots.\n\n"
         "## 2.0.0")

    edit("tools/build-iso.sh",
         '         "$IR/var/log" "$IR/root" "$IR/opt/notatnik" "$IR/lib/modules" \\\n'
         '         "$IR/usr/share/kbd/keymaps" "$IR/usr/share/kbd/consolefonts" "$IR/usr/share/kbd/unimaps"',
         '         "$IR/var/log" "$IR/root" "$IR/opt/notatnik" "$IR/lib/modules" \\\n'
         '         "$IR/etc/modprobe.d" \\\n'
         '         "$IR/usr/share/kbd/keymaps" "$IR/usr/share/kbd/consolefonts" "$IR/usr/share/kbd/unimaps"\n'
         '\n'
         '# This machine is silent on purpose: no sound card driver is ever loaded and\n'
         '# the PC speaker is blocked, so nothing can beep or play audio.\n'
         'cat > "$IR/etc/modprobe.d/silence.conf" <<\'SILENCE\'\n'
         'blacklist pcspkr\n'
         'blacklist snd\n'
         'blacklist snd_pcsp\n'
         'blacklist snd_hda_intel\n'
         'blacklist snd_hda_codec\n'
         'blacklist snd_hda_codec_realtek\n'
         'blacklist snd_hda_codec_generic\n'
         'install pcspkr /bin/true\n'
         'SILENCE')

    edit("tools/build-iso.sh",
         "  APPEND console=tty0 quiet loglevel=3",
         "  APPEND console=tty0 quiet loglevel=3 "
         "modprobe.blacklist=pcspkr,snd_pcsp,snd,snd_hda_intel,snd_hda_codec,"
         "snd_hda_codec_realtek,snd_hda_codec_generic")

    edit("tools/live-init.sh",
         "# Laptop extras: battery, AC, ThinkPad ACPI, fan, disks, USB and file systems.\n"
         "@@MODULES@@",
         "# Laptop extras: battery, AC, ThinkPad ACPI, fan, disks, USB and file systems.\n"
         "# No audio module is loaded and /etc/modprobe.d/silence.conf blocks the PC\n"
         "# speaker, so this machine stays quiet.\n"
         "@@MODULES@@")

    edit("tools/live-init.sh",
         "printf '\\033[2J\\033[H'",
         "# The console bell is off as well, so no escape sequence can beep.\n"
         "printf '\\033[2J\\033[H'")

    edit("tools/verify-iso.py",
         '    for required in (b"./init", b"./opt/notatnik/notatnik", b"./opt/notatnik/lessons/"):\n'
         "        if required not in packed:\n"
         '            raise SystemExit("initramfs is missing %s" % required.decode())\n'
         '    print("initramfs: cpio ok, %d bytes unpacked" % len(packed))',
         '    for required in (b"./init", b"./opt/notatnik/notatnik", b"./opt/notatnik/lessons/",\n'
         '                     b"./etc/modprobe.d/silence.conf"):\n'
         "        if required not in packed:\n"
         '            raise SystemExit("initramfs is missing %s" % required.decode())\n'
         '    for forbidden in (b"pcspkr.ko", b"snd-pcsp.ko", b"snd-hda-intel.ko", b"snd-hda-codec.ko"):\n'
         "        if forbidden in packed:\n"
         '            raise SystemExit("initramfs contains sound support: %s" % forbidden.decode())\n'
         '    print("initramfs: cpio ok, %d bytes unpacked, no sound modules" % len(packed))')

    edit("tools/verify-iso.py",
         '"""Check a Notatnik ISO without booting it.',
         '"""Check a Notatnik ISO without booting it, including that it is silent.')

    edit("README.md",
         "- battery, AC, ThinkPad ACPI, USB storage, FAT and ext4 are loaded at boot",
         "- battery, AC, ThinkPad ACPI, USB storage, FAT and ext4 are loaded at boot\n"
         "- the image is silent: no audio module, no sound card driver, and the PC\n"
         "  speaker and console bell are blocked, so the machine never beeps or plays\n"
         "  anything")

    trigger = ROOT / ".rename-now"
    if trigger.exists():
        trigger.unlink()

    print("renamed to Notatnik")


if __name__ == "__main__":
    main()

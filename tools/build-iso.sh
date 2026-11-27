#!/bin/sh
# Build the bootable Notatnik live ISO.
#
#   sh tools/build-iso.sh            (or: make iso)
#
# Needs: make, gcc, python3 with pycdlib (pip install pycdlib), curl and tar.
# Downloads a pinned Debian kernel, Alpine busybox and the syslinux bootloader
# into build/cache once, then builds build/notatnik-<version>-amd64.iso.

set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
VERSION=$(sed -n 's/^#define NOTATNIK_VERSION "\([^"]*\)"/\1/p' "$ROOT/src/version.h")
if [ -z "$VERSION" ]; then
    echo "cannot read NOTATNIK_VERSION from src/version.h" >&2
    exit 1
fi

CACHE=${CACHE_DIR:-$ROOT/build/cache}
WORK=${WORK_DIR:-$ROOT/build/iso}
OUT=${OUT:-$ROOT/build/notatnik-$VERSION-amd64.iso}

KERNEL_DEB=linux-image-6.1.0-50-amd64_6.1.176-1_amd64.deb
KERNEL_URL=http://deb.debian.org/debian/pool/main/l/linux-signed-amd64/$KERNEL_DEB
BUSYBOX_APK=busybox-static-1.36.1-r31.apk
BUSYBOX_URL=https://dl-cdn.alpinelinux.org/alpine/v3.20/main/x86_64/$BUSYBOX_APK
SYSLINUX_APK=syslinux-6.04_pre1-r15.apk
SYSLINUX_URL=https://dl-cdn.alpinelinux.org/alpine/v3.20/main/x86_64/$SYSLINUX_APK
MUSL_APK=musl-1.2.5-r4.apk
MUSL_URL=https://dl-cdn.alpinelinux.org/alpine/v3.20/main/x86_64/$MUSL_APK
KBD_APK=kbd-2.6.4-r0.apk
KBD_URL=https://dl-cdn.alpinelinux.org/alpine/v3.20/main/x86_64/$KBD_APK
KBDMISC_APK=kbd-misc-2.6.4-r0.apk
KBDMISC_URL=https://dl-cdn.alpinelinux.org/alpine/v3.20/main/x86_64/$KBDMISC_APK

PYTHON=${PYTHON:-python3}

for tool in curl tar gzip "$PYTHON"; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "missing tool: $tool" >&2
        exit 1
    fi
done

fetch() {
    url=$1
    destination=$2
    [ -f "$destination" ] && return 0
    echo "downloading $(basename "$destination")"
    curl -fsSL --retry 3 --connect-timeout 20 -o "$destination.part" "$url"
    mv "$destination.part" "$destination"
}

mkdir -p "$CACHE" "$(dirname "$OUT")"
fetch "$KERNEL_URL" "$CACHE/$KERNEL_DEB"
fetch "$BUSYBOX_URL" "$CACHE/$BUSYBOX_APK"
fetch "$SYSLINUX_URL" "$CACHE/$SYSLINUX_APK"
fetch "$MUSL_URL" "$CACHE/$MUSL_APK"
fetch "$KBD_URL" "$CACHE/$KBD_APK"
fetch "$KBDMISC_URL" "$CACHE/$KBDMISC_APK"

rm -rf "$WORK"
mkdir -p "$WORK/kernel" "$WORK/busybox" "$WORK/syslinux" "$WORK/musl" "$WORK/kbd" "$WORK/kbdmisc"

echo "unpacking kernel, busybox and syslinux"
"$PYTHON" "$ROOT/tools/deb_extract.py" "$CACHE/$KERNEL_DEB" "$WORK/kernel"
tar -xzf "$CACHE/$BUSYBOX_APK" -C "$WORK/busybox" 2>/dev/null || true
tar -xzf "$CACHE/$SYSLINUX_APK" -C "$WORK/syslinux" 2>/dev/null || true
tar -xzf "$CACHE/$MUSL_APK" -C "$WORK/musl" 2>/dev/null || true
tar -xzf "$CACHE/$KBD_APK" -C "$WORK/kbd" 2>/dev/null || true
tar -xzf "$CACHE/$KBDMISC_APK" -C "$WORK/kbdmisc" \
    usr/share/keymaps/xkb/pl.map.gz usr/share/consolefonts/lat2a-16.psfu.gz 2>/dev/null || true

KERNEL_VERSION=$(ls "$WORK/kernel/lib/modules" | head -n 1)
VMLINUZ=$(ls "$WORK/kernel/boot/vmlinuz-"* | head -n 1)
MODULES_DIR="$WORK/kernel/lib/modules/$KERNEL_VERSION"
SYSLINUX_DIR="$WORK/syslinux/usr/share/syslinux"

if [ ! -f "$VMLINUZ" ] || [ ! -d "$MODULES_DIR" ]; then
    echo "kernel package layout not understood" >&2
    exit 1
fi

echo "building notatnik $VERSION"
make -C "$ROOT" -s
make -C "$ROOT" -s static

IR="$WORK/initramfs"
mkdir -p "$IR/bin" "$IR/etc" "$IR/proc" "$IR/sys" "$IR/dev" "$IR/tmp" "$IR/run" \
         "$IR/var/log" "$IR/root" "$IR/opt/notatnik" "$IR/lib/modules" \
         "$IR/etc/modprobe.d" \
         "$IR/usr/share/kbd/keymaps" "$IR/usr/share/kbd/consolefonts" "$IR/usr/share/kbd/unimaps"

# This machine is silent on purpose: no sound card driver is ever loaded and
# the PC speaker is blocked, so nothing can beep or play audio.
cat > "$IR/etc/modprobe.d/silence.conf" <<'SILENCE'
blacklist pcspkr
blacklist snd
blacklist snd_pcsp
blacklist snd_hda_intel
blacklist snd_hda_codec
blacklist snd_hda_codec_realtek
blacklist snd_hda_codec_generic
install pcspkr /bin/true
SILENCE

cp "$WORK/busybox/bin/busybox.static" "$IR/bin/busybox"
chmod 755 "$IR/bin/busybox"
for applet in sh mount umount insmod sleep cat echo clear poweroff reboot mkdir blkid ls \
              cp mv rm grep sed awk cut tr head tail printf sync chmod df dmesg; do
    ln -sf busybox "$IR/bin/$applet"
done

# Polish letters on a bare console: a Latin-2 font and the pl keymap.
cp "$WORK/musl/lib/ld-musl-x86_64.so.1" "$IR/lib/ld-musl-x86_64.so.1"
ln -sf ld-musl-x86_64.so.1 "$IR/lib/libc.musl-x86_64.so.1"
cp "$WORK/kbd/usr/bin/loadkeys" "$WORK/kbd/usr/sbin/setfont" "$IR/bin/"
gzip -dc "$WORK/kbdmisc/usr/share/keymaps/xkb/pl.map.gz" > "$IR/usr/share/kbd/keymaps/pl.map"
gzip -dc "$WORK/kbdmisc/usr/share/consolefonts/lat2a-16.psfu.gz" > "$IR/usr/share/kbd/consolefonts/lat2a-16.psfu"
# The Latin-2 font has no built-in unicode table, so build one: glyph 0xA0-0xFF
# are ISO 8859-2, which is where Polish letters live on a console font.
"$PYTHON" - "$IR/usr/share/kbd/unimaps/lat2.uni" <<'PY'
import sys

lines = ["# Notatnik Latin-2 console font: font position -> unicode"]
for byte in range(0x20, 0x7F):
    lines.append("0x%03X U+%04X" % (byte, byte))
for byte in range(0xA0, 0x100):
    lines.append("0x%03X U+%04X" % (byte, ord(bytes([byte]).decode("iso-8859-2"))))
with open(sys.argv[1], "w") as handle:
    handle.write("\n".join(lines) + "\n")
PY
chmod 755 "$IR/bin/loadkeys" "$IR/bin/setfont"

cp "$ROOT/build/notatnik-static" "$IR/opt/notatnik/notatnik"
chmod 755 "$IR/opt/notatnik/notatnik"
cp -a "$ROOT/lessons" "$IR/opt/notatnik/lessons"

echo "collecting laptop kernel modules"
"$PYTHON" "$ROOT/tools/collect-modules.py" "$MODULES_DIR" "$IR" \
    battery ac thinkpad_acpi usbhid vfat ext4 usb-storage sd_mod \
    xhci-hcd xhci-pci ehci-hcd ehci-pci uhci-hcd ohci-hcd \
    ata_piix ahci sr_mod nls_cp437 nls_iso8859-1 nls_utf8 \
    nls_ascii nls_cp850 > "$WORK/modules.txt"

"$PYTHON" - "$ROOT/tools/live-init.sh" "$WORK/modules.txt" "$IR/init" <<'PY'
import sys

template, modules, output = sys.argv[1:4]
text = open(template).read()
lines = [line.strip() for line in open(modules) if line.strip()]
body = "\n".join("    " + line + " 2>/dev/null || true" for line in lines)
open(output, "w").write(text.replace("@@MODULES@@", body))
PY
chmod 755 "$IR/init"

cat > "$IR/etc/motd" <<'MOTD'
Notatnik live
MOTD

echo "packing initramfs"
"$PYTHON" "$ROOT/tools/cpio_newc.py" create "$IR" "$WORK/initramfs.img.gz"

ISO_ROOT="$WORK/iso"
mkdir -p "$ISO_ROOT/boot" "$ISO_ROOT/isolinux"
cp "$VMLINUZ" "$ISO_ROOT/boot/vmlinuz"
cp "$WORK/initramfs.img.gz" "$ISO_ROOT/boot/initrd"
cp "$SYSLINUX_DIR/isolinux.bin" "$ISO_ROOT/isolinux/isolinux.bin"
cp "$SYSLINUX_DIR/ldlinux.c32" "$ISO_ROOT/isolinux/ldlinux.c32"

cat > "$ISO_ROOT/isolinux/isolinux.cfg" <<'CFG'
DEFAULT notatnik
PROMPT 0
TIMEOUT 30
LABEL notatnik
  MENU LABEL Notatnik (text only)
  KERNEL /boot/vmlinuz
  INITRD /boot/initrd
  APPEND console=tty0 quiet loglevel=3 modprobe.blacklist=pcspkr,snd_pcsp,snd,snd_hda_intel,snd_hda_codec,snd_hda_codec_realtek,snd_hda_codec_generic
CFG

echo "writing ISO"
"$PYTHON" "$ROOT/tools/mkiso.py" "$ISO_ROOT" "$OUT" "$ISO_ROOT/isolinux/isolinux.bin"

echo "verifying ISO"
"$PYTHON" "$ROOT/tools/verify-iso.py" "$OUT" "$VMLINUZ" "$WORK/initramfs.img.gz" \
    "$ISO_ROOT/isolinux/isolinux.bin"

echo
echo "built $OUT"

#!/usr/bin/env python3
"""Check a Notatnik ISO without booting it, including that it is silent.

Usage: verify-iso.py IMAGE.iso [KERNEL] [INITRAMFS] [ISOLINUX_BIN]

Verifies the ISO9660 layout, the El Torito catalog, the isolinux boot info
table checksum, and the kernel and initramfs contents.
"""
import gzip
import hashlib
import io
import os
import struct
import sys

import pycdlib

SECTOR = 2048


def read_member(iso, path):
    buffer = io.BytesIO()
    iso.get_file_from_iso_fp(buffer, iso_path=path)
    return buffer.getvalue()


def boot_info_table_checksum(data):
    """32-bit sum over the boot file, skipping the 64-byte table area."""
    body = bytes(data)
    body += b"\0" * (((len(body) + SECTOR - 1) // SECTOR) * SECTOR - len(body))
    checksum = 0
    for offset in range(64, len(body), 4):
        checksum = (checksum + struct.unpack_from("<I", body, offset)[0]) & 0xFFFFFFFF
    return checksum


def find_boot_record(raw):
    for sector in range(16, 24):
        chunk = raw[sector * SECTOR:(sector + 1) * SECTOR]
        if len(chunk) < SECTOR:
            break
        if chunk[0] == 0 and chunk[1:6] == b"CD001" and b"EL TORITO" in chunk[:40]:
            return sector, struct.unpack_from("<I", chunk, 71)[0]
    raise SystemExit("no El Torito boot record in the volume descriptor set")


def parse_catalog(catalog):
    if len(catalog) < 64:
        raise SystemExit("boot catalog is too short")
    if catalog[0] != 0x01 or catalog[30:32] != b"\x55\xaa":
        raise SystemExit("boot catalog validation entry is wrong")

    entries = []

    def read_entry(offset, platform):
        chunk = catalog[offset:offset + 32]
        if len(chunk) < 32:
            raise SystemExit("boot catalog ends inside an entry")
        indicator = chunk[0]
        media = chunk[1]
        count = struct.unpack_from("<H", chunk, 6)[0]
        load_rba = struct.unpack_from("<I", chunk, 8)[0]
        entries.append({
            "platform": platform,
            "bootable": indicator == 0x88,
            "media": media,
            "sectors": count,
            "rba": load_rba,
        })

    read_entry(32, 0)

    offset = 64
    platform = None
    while offset + 32 <= len(catalog):
        header = catalog[offset]
        if header == 0x91:
            platform = catalog[offset + 1]
            offset += 32
            continue
        if header == 0x88:
            if platform is None:
                raise SystemExit("boot entry outside a section")
            read_entry(offset, platform)
            offset += 32
            continue
        break
    return entries


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2

    image = argv[1]
    kernel = argv[2] if len(argv) > 2 else None
    initramfs = argv[3] if len(argv) > 3 else None
    isolinux_bin = argv[4] if len(argv) > 4 else None

    with open(image, "rb") as handle:
        raw = handle.read()

    iso = pycdlib.PyCdlib()
    iso.open(image)

    paths = []
    for directory, _dirs, files in iso.walk(iso_path="/"):
        for name in files:
            paths.append((directory.rstrip("/") + "/" + name).replace("//", "/"))
    print("files in ISO: %d" % len(paths))
    for path in sorted(paths):
        print("  " + path)

    for required in ("/BOOT/VMLINUZ.;1", "/BOOT/INITRD.;1", "/ISOLINUX/ISOLINUX.BIN;1",
                     "/ISOLINUX/ISOLINUX.CFG;1"):
        if required not in paths:
            raise SystemExit("ISO is missing %s" % required)

    boot_sector, catalog_lba = find_boot_record(raw)
    print("boot record in sector %d, catalog at %d" % (boot_sector, catalog_lba))
    catalog = raw[catalog_lba * SECTOR:(catalog_lba + 4) * SECTOR]
    entries = parse_catalog(catalog)
    for entry in entries:
        print("  boot entry: platform 0x%02X, media %d, %d sectors, lba %d"
              % (entry["platform"], entry["media"], entry["sectors"], entry["rba"]))

    platforms = {entry["platform"] for entry in entries}
    if 0 not in platforms:
        raise SystemExit("no BIOS (platform 0) boot entry")
    for entry in entries:
        if not entry["bootable"] or entry["rba"] == 0:
            raise SystemExit("boot entry is not bootable or has no load address")

    kernel_bytes = read_member(iso, "/BOOT/VMLINUZ.;1")
    initrd_bytes = read_member(iso, "/BOOT/INITRD.;1")
    print("kernel: %d bytes" % len(kernel_bytes))
    print("initramfs: %d bytes" % len(initrd_bytes))

    if kernel:
        expected = hashlib.sha256(open(kernel, "rb").read()).hexdigest()
        if expected != hashlib.sha256(kernel_bytes).hexdigest():
            raise SystemExit("kernel in ISO differs from the source file")

    packed = gzip.decompress(initrd_bytes)
    if b"TRAILER!!!" not in packed:
        raise SystemExit("initramfs is not a cpio archive")
    for required in (b"./init", b"./opt/notatnik/notatnik", b"./opt/notatnik/lessons/",
                     b"./etc/modprobe.d/silence.conf"):
        if required not in packed:
            raise SystemExit("initramfs is missing %s" % required.decode())
    for forbidden in (b"pcspkr.ko", b"snd-pcsp.ko", b"snd-hda-intel.ko", b"snd-hda-codec.ko"):
        if forbidden in packed:
            raise SystemExit("initramfs contains sound support: %s" % forbidden.decode())
    print("initramfs: cpio ok, %d bytes unpacked, no sound modules" % len(packed))

    if initramfs:
        source = gzip.decompress(open(initramfs, "rb").read())
        if hashlib.sha256(source).hexdigest() != hashlib.sha256(packed).hexdigest():
            raise SystemExit("initramfs in ISO differs from the built one")

    bios = [entry for entry in entries if entry["platform"] == 0][0]
    pvd_lba, lba, length, checksum = struct.unpack_from(
        "<IIII", raw, bios["rba"] * SECTOR + 8)
    if pvd_lba != 16 or lba != bios["rba"] or length == 0:
        raise SystemExit("isolinux boot info table was not patched")
    boot_image = raw[bios["rba"] * SECTOR:bios["rba"] * SECTOR + length]
    if len(boot_image) != length:
        raise SystemExit("boot info table length runs past the ISO")
    if boot_info_table_checksum(boot_image) != checksum:
        raise SystemExit("isolinux boot info table checksum mismatch")
    if isolinux_bin:
        source = open(isolinux_bin, "rb").read()
        if length != len(source):
            raise SystemExit("boot info table length does not match isolinux.bin")
        if source[72:] != boot_image[72:]:
            raise SystemExit("isolinux payload differs from the source file")
    print("isolinux: boot info table checksum ok, BIOS entry points at it")

    iso.close()
    print("ISO verified")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

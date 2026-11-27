#!/usr/bin/env python3
"""Write the Lesson OS ISO9660 image with a BIOS El Torito boot entry.

Usage: mkiso.py ISO_ROOT OUTPUT.iso ISOLINUX_BIN
"""
import os
import sys

import pycdlib


def iso_name(name, used):
    base, _, extension = name.partition(".")
    base = "".join(c for c in base.upper() if c.isalnum() or c in "_-")[:8] or "FILE"
    extension = "".join(c for c in extension.upper() if c.isalnum())[:3]
    candidate = "%s.%s;1" % (base, extension)
    counter = 1
    while candidate in used:
        candidate = "%s.%s;1" % (base[:7] + str(counter), extension)
        counter += 1
    used.add(candidate)
    return candidate


def walk(iso, root):
    """Add every directory first, then the files, so parents always exist."""
    directories = []
    files = []
    for base, subdirs, names in os.walk(root):
        subdirs.sort()
        names.sort()
        relative = os.path.relpath(base, root)
        if relative != ".":
            directories.append(relative)
        for name in names:
            files.append(os.path.join(relative, name) if relative != "." else name)

    directories.sort(key=lambda path: path.count(os.sep))
    for relative in directories:
        parts = relative.split(os.sep)
        iso.add_directory(
            "/" + "/".join(part.upper() for part in parts),
            rr_name=parts[-1],
            joliet_path="/" + "/".join(parts),
        )

    handles = []
    for relative in files:
        parts = relative.split(os.sep)
        name = parts[-1]
        used = set()
        iso_path = "/" + "/".join(part.upper() for part in parts[:-1])
        if iso_path == "/":
            iso_path = ""
        iso_path += "/" + iso_name(name, used)
        source = os.path.join(root, relative)
        handle = open(source, "rb")
        handles.append(handle)
        iso.add_fp(
            handle,
            os.path.getsize(source),
            iso_path,
            rr_name=name,
            joliet_path="/" + "/".join(parts),
        )
    return handles


def main(argv):
    if len(argv) != 4:
        print(__doc__)
        return 2

    root, output, isolinux = argv[1:4]

    iso = pycdlib.PyCdlib()
    iso.new(interchange_level=3, joliet=3, rock_ridge="1.09", vol_ident="LESSONOS")
    handles = walk(iso, root)

    iso.add_eltorito(
        "/ISOLINUX/ISOLINUX.BIN;1",
        bootcatfile="/ISOLINUX/BOOT.CAT;1",
        boot_load_size=4,
        boot_info_table=True,
        media_name="noemul",
    )

    iso.write(output)
    iso.close()
    for handle in handles:
        handle.close()
    print("wrote %s (%d bytes)" % (output, os.path.getsize(output)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

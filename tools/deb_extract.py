#!/usr/bin/env python3
"""Extract a .deb into a directory without dpkg.

Usage: deb_extract.py PACKAGE.deb DIRECTORY
"""
import io
import sys
import tarfile


def members(data):
    if not data.startswith(b"!<arch>\n"):
        raise SystemExit("not a .deb (ar) archive")
    offset = 8
    while offset + 60 <= len(data):
        header = data[offset:offset + 60]
        name = header[0:16].decode("ascii", "replace").strip()
        size = int(header[48:58].decode("ascii").strip())
        start = offset + 60
        yield name, data[start:start + size]
        offset = start + size + (size % 2)


def main(argv):
    if len(argv) != 3:
        print(__doc__)
        return 2

    with open(argv[1], "rb") as handle:
        data = handle.read()

    payload = None
    for name, blob in members(data):
        if name.startswith("data.tar"):
            payload = blob
            break
    if payload is None:
        raise SystemExit("no data.tar member in %s" % argv[1])

    with tarfile.open(fileobj=io.BytesIO(payload)) as archive:
        archive.extractall(argv[2], filter="data")
    print("extracted %s" % argv[1])
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

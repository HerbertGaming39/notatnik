#!/usr/bin/env python3
"""Tiny newc cpio reader/writer used to build the Lesson OS live ISO.

Usage:
  cpio_newc.py extract ARCHIVE DIRECTORY
  cpio_newc.py create  DIRECTORY ARCHIVE

Only what an initramfs needs is supported: directories, regular files,
symbolic links and hard links. Device nodes are skipped when extracting
(they are created by devtmpfs at boot) and never written when packing.
"""
import os
import stat
import sys

MAGIC = b"070701"
HEADER_SIZE = 110


def _pad4(value):
    return (4 - (value % 4)) % 4


def extract(archive_path, directory):
    with open(archive_path, "rb") as handle:
        data = handle.read()

    offset = 0
    pending_dirs = []
    hardlinks = {}
    count = 0

    while offset + HEADER_SIZE <= len(data):
        header = data[offset:offset + HEADER_SIZE]
        if header[:6] != MAGIC:
            raise SystemExit("not a newc archive at offset %d" % offset)
        fields = [int(header[6 + i * 8:14 + i * 8], 16) for i in range(13)]
        ino, mode, uid, gid, nlink, mtime, size, devmajor, devminor, rdevmajor, rdevminor, namesize, _check = fields

        name_start = offset + HEADER_SIZE
        name = data[name_start:name_start + namesize - 1].decode("utf-8", "replace")
        data_start = name_start + namesize
        data_start += _pad4(data_start)
        payload = data[data_start:data_start + size]
        offset = data_start + size
        offset += _pad4(offset)

        if name == "TRAILER!!!":
            break
        count += 1

        relative = name.lstrip("/")
        target = os.path.join(directory, relative) if relative else directory
        kind = stat.S_IFMT(mode)

        if kind == stat.S_IFDIR:
            os.makedirs(target, exist_ok=True)
            pending_dirs.append((target, mode))
        elif kind == stat.S_IFLNK:
            os.makedirs(os.path.dirname(target) or directory, exist_ok=True)
            link = payload.decode("utf-8", "replace")
            if os.path.islink(target) or os.path.exists(target):
                os.remove(target)
            os.symlink(link, target)
        elif kind == stat.S_IFREG:
            key = (devmajor, devminor, ino)
            if nlink > 1 and size == 0 and key in hardlinks:
                os.makedirs(os.path.dirname(target) or directory, exist_ok=True)
                if os.path.lexists(target):
                    os.remove(target)
                os.link(hardlinks[key], target)
            else:
                os.makedirs(os.path.dirname(target) or directory, exist_ok=True)
                if os.path.lexists(target):
                    os.remove(target)
                with open(target, "wb") as out:
                    out.write(payload)
                os.chmod(target, stat.S_IMODE(mode))
                if nlink > 1:
                    hardlinks[key] = target
        else:
            # device nodes and fifos: devtmpfs builds them at boot
            continue

    for target, mode in reversed(pending_dirs):
        os.chmod(target, stat.S_IMODE(mode))
    return count


def _entries(directory):
    entries = []
    for root, dirs, files in os.walk(directory):
        dirs.sort()
        files.sort()
        entries.append(root)
        for name in dirs:
            entries.append(os.path.join(root, name))
        for name in files:
            entries.append(os.path.join(root, name))
    entries.sort(key=lambda path: os.path.relpath(path, directory))
    return entries


def create(directory, archive_path, compression="none"):
    directory = os.path.abspath(directory)
    inode = 1
    chunks = []

    def header(name, mode, size, nlink, ino, mtime, rdevmajor=0, rdevminor=0):
        name_bytes = name.encode() + b"\0"
        fields = [ino, mode, 0, 0, nlink, int(mtime), size, 0, 0, rdevmajor, rdevminor, len(name_bytes), 0]
        text = MAGIC + b"".join(b"%08X" % (field & 0xFFFFFFFF) for field in fields)
        block = text + name_bytes
        block += b"\0" * _pad4(len(block))
        return block

    for path in _entries(directory):
        relative = os.path.relpath(path, directory)
        name = "." if relative == "." else "./" + relative.replace(os.sep, "/")
        info = os.lstat(path)
        mtime = info.st_mtime
        if stat.S_ISDIR(info.st_mode):
            chunks.append(header(name, stat.S_IFDIR | 0o755, 0, 2, inode, mtime))
        elif stat.S_ISLNK(info.st_mode):
            target = os.readlink(path).encode()
            chunks.append(header(name, stat.S_IFLNK | 0o777, len(target), 1, inode, mtime))
            chunks.append(target + b"\0" * _pad4(len(target)))
        elif stat.S_ISREG(info.st_mode):
            with open(path, "rb") as handle:
                payload = handle.read()
            chunks.append(header(name, stat.S_IFREG | (stat.S_IMODE(info.st_mode) or 0o644),
                                 len(payload), 1, inode, mtime))
            chunks.append(payload + b"\0" * _pad4(len(payload)))
        else:
            continue
        inode += 1

    chunks.append(header("TRAILER!!!", 0, 0, 1, 0, 0))
    blob = b"".join(chunks)
    if compression == "gzip":
        import gzip
        with gzip.open(archive_path, "wb", compresslevel=6) as out:
            out.write(blob)
    else:
        with open(archive_path, "wb") as out:
            out.write(blob)
    return len(blob)


def main(argv):
    if len(argv) != 4 or argv[1] not in ("extract", "create"):
        print(__doc__)
        return 2
    if argv[1] == "extract":
        archive = argv[2]
        with open(archive, "rb") as probe:
            magic = probe.read(2)
        if magic == b"\x1f\x8b":
            import gzip
            with gzip.open(archive, "rb") as handle:
                data = handle.read()
            temporary = archive + ".raw"
            with open(temporary, "wb") as out:
                out.write(data)
            count = extract(temporary, argv[3])
            os.remove(temporary)
        else:
            count = extract(archive, argv[3])
        print("extracted %d entries" % count)
        return 0

    compression = "gzip" if argv[3].endswith(".gz") else "none"
    size = create(argv[2], argv[3], compression)
    print("wrote %s (%d bytes)" % (argv[3], size))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

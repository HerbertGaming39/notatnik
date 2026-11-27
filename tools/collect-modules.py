#!/usr/bin/env python3
"""Copy a kernel module and everything it depends on into an initramfs.

Usage:
  collect-modules.py MODULES_DIR INITRAMFS_ROOT MODULE [MODULE ...]

MODULES_DIR is e.g. /lib/modules/6.1.0-50-amd64 from the kernel package.
Prints one "insmod <path>" line per module, in load order.
"""
import os
import re
import shutil
import sys


def module_name(path):
    return os.path.splitext(os.path.basename(path))[0].replace("-", "_")


def scan(root):
    index = {}
    for base, _dirs, files in os.walk(root):
        for name in files:
            if name.endswith(".ko"):
                path = os.path.join(base, name)
                index.setdefault(module_name(path), path)
    return index


def depends_of(path):
    with open(path, "rb") as handle:
        data = handle.read()
    found = re.search(rb"depends=([A-Za-z0-9_,\-]*)\x00", data)
    if not found:
        return []
    return [item for item in found.group(1).decode().split(",") if item]


def closure(index, seeds):
    order = []
    seen = set()

    def visit(name):
        key = name.replace("-", "_")
        if key in seen or key not in index:
            return
        seen.add(key)
        for dependency in depends_of(index[key]):
            visit(dependency)
        order.append(key)

    for seed in seeds:
        visit(seed)
    return order


def main(argv):
    if len(argv) < 4:
        print(__doc__)
        return 2

    modules_dir = os.path.abspath(argv[1])
    initramfs_root = os.path.abspath(argv[2])
    seeds = argv[3:]

    version = os.path.basename(modules_dir)
    index = scan(modules_dir)
    if not index:
        print("no .ko files under %s" % modules_dir, file=sys.stderr)
        return 1

    missing = [seed for seed in seeds if seed.replace("-", "_") not in index]
    if missing:
        print("warning: modules not found: %s" % ", ".join(missing), file=sys.stderr)

    destination_root = os.path.join(initramfs_root, "lib", "modules", version)
    for name in closure(index, seeds):
        source = index[name]
        relative = os.path.relpath(source, modules_dir)
        target = os.path.join(destination_root, relative)
        os.makedirs(os.path.dirname(target), exist_ok=True)
        shutil.copyfile(source, target)
        print("insmod /lib/modules/%s/%s" % (version, relative.replace(os.sep, "/")))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

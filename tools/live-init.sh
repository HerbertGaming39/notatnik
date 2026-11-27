#!/bin/sh
# Notatnik live system init, running from the initramfs.
# @@MODULES@@ is replaced by tools/build-iso.sh.

export PATH=/bin:/sbin
export HOME=/root
export TERM=linux

mount -t proc proc /proc 2>/dev/null
mount -t sysfs sysfs /sys 2>/dev/null
mount -t devtmpfs devtmpfs /dev 2>/dev/null
mkdir -p /dev/pts /dev/shm /tmp /run /var/log /persist
mount -t devpts devpts /dev/pts 2>/dev/null
mount -t tmpfs tmpfs /dev/shm 2>/dev/null
mount -t tmpfs tmpfs /tmp 2>/dev/null

# Laptop extras: battery, AC, ThinkPad ACPI, fan, disks, USB and file systems.
# No audio module is loaded and /etc/modprobe.d/silence.conf blocks the PC
# speaker, so this machine stays quiet.
@@MODULES@@

# A USB stick labelled NOTATNIK keeps your work between boots.
DEVICE=""
attempt=0
while [ "$attempt" -lt 20 ]; do
    attempt=$((attempt + 1))
    # busybox blkid has no -t/-o, so read its list and pick the label.
    # The ISO itself is labelled NOTATNIK too, so skip the CD.
    DEVICE=$(blkid 2>/dev/null | grep 'LABEL="NOTATNIK"' | grep -v 'TYPE="iso9660"' | cut -d: -f1 | head -n 1)
    [ -n "$DEVICE" ] && break
    sleep 1
done

ln -sf /proc/mounts /etc/mtab 2>/dev/null
if [ -n "$DEVICE" ]; then
    mount -t vfat -o rw "$DEVICE" /persist 2>/dev/null ||
    mount -t ext4 -o rw "$DEVICE" /persist 2>/dev/null ||
    mount -o rw "$DEVICE" /persist 2>/dev/null
fi

PERSIST=""
if [ -n "$DEVICE" ] && grep -q ' /persist ' /proc/mounts; then
    PERSIST=/persist
    export HOME="$PERSIST"
    mkdir -p "$PERSIST/lessons"
    if ! ls "$PERSIST/lessons"/*.txt >/dev/null 2>&1; then
        cp -a /opt/notatnik/lessons/. "$PERSIST/lessons/" 2>/dev/null || true
    fi
    cd "$PERSIST" || cd /opt/notatnik
else
    cd /opt/notatnik || cd /
fi

if [ -c /dev/tty1 ]; then
    exec </dev/tty1 >/dev/tty1 2>&1
fi

# Polish letters on the bare console: Latin-2 font first, then the keyboard.
if [ -f /usr/share/kbd/consolefonts/lat2a-16.psfu ]; then
    setfont -u /usr/share/kbd/unimaps/lat2.uni -C /dev/tty1 \
        /usr/share/kbd/consolefonts/lat2a-16.psfu 2>/dev/null || true
fi
if [ -f /usr/share/kbd/keymaps/pl.map ]; then
    loadkeys -C /dev/tty1 /usr/share/kbd/keymaps/pl.map 2>/dev/null || true
fi

# The console bell is off as well, so no escape sequence can beep.
printf '\033[2J\033[H'
printf 'Notatnik live\n\n'
if [ -n "$PERSIST" ]; then
    printf 'Twoje teksty zapisuja sie na sticku NOTATNIK.\n\n'
else
    printf 'Brak sticka NOTATNIK, wiec teksty zyja tylko do wylaczenia.\n'
    printf 'Oznacz stick nazwa NOTATNIK (FAT32 lub ext4), aby nic nie ginelo.\n\n'
fi
printf 'Polskie litery: prawy Alt + litera.\n'
printf 'F1 pokazuje pomoc, Ctrl+Q zapisuje i zamyka.\n\n'

/opt/notatnik/notatnik

printf '\n\nNotatnik has closed.\n'
if [ -n "$PERSIST" ]; then
    sync
    umount /persist 2>/dev/null
fi
printf 'Powering off in 5 seconds. Press Ctrl+Alt+Del to reboot instead.\n'
sleep 5
poweroff -f

#!/bin/bash
# Krok 1: bez snapow. Na laptopie zostaje tylko apt (paczki .deb).
set -euo pipefail

# shellcheck source=../lib/common.sh
. "$(dirname "${BASH_SOURCE[0]}")/../lib/common.sh"

log "Snap: usuwam snapd i blokuje jego powrot"

if [ "$DISTRO" = debian ]; then
  # Debian nie ma snapow w ogole, wiec nie ma czego usuwac ani czyscic.
  ok "Debian: snapow tu nie ma"
else
  for unit in snapd.service snapd.socket snapd.seeded.service snapd.apparmor.service; do
    mask_unit "$unit"
  done

  apt_purge snapd plasma-discover-backend-snap gnome-software-plugin-snap

  # Atrapy snapowe (np. firefox w wersji "1:1snap...") usuwamy,
  # prawdziwych paczek .deb nie ruszamy.
  for pkg in firefox thunderbird; do
    if pkg_installed "$pkg" && dpkg-query -W -f='${Version}' "$pkg" 2>/dev/null | grep -qi snap; then
      apt_purge "$pkg"
    fi
  done

  run rm -rf /snap /var/snap /var/lib/snapd /var/cache/snapd
fi

# Przypinka dziala na obu systemach: nawet gdy ktos dorzuci repozytorium
# z snapd, apt go nie zainstaluje.
write_conf /etc/apt/preferences.d/00-notatnik-bez-snapa <<'EOF'
# Notatnik: na tym laptopie nie ma snapow. Wszystko idzie przez apt.
Package: snapd
Pin: release *
Pin-Priority: -1

Package: snap-confine
Pin: release *
Pin-Priority: -1

Package: ubuntu-core-launcher
Pin: release *
Pin-Priority: -1
EOF

ok "snap usuniety, apt nie pozwoli go zainstalowac ponownie"

#!/bin/bash
# Krok 4: blokada gier. Bez Steama, bez Lutris, bez Wine, bez paczek gier.
set -euo pipefail

# shellcheck source=../lib/common.sh
. "$(dirname "${BASH_SOURCE[0]}")/../lib/common.sh"

log "Gry: blokuje instalacje Steama i cala reszte"

if [ "$DRY_RUN" = 0 ]; then
  mkdir -p /etc/notatnik
fi

write_conf /etc/notatnik/blocked-games.txt <<'EOF'
steam
lutris
wine
winetricks
playonlinux
heroic
minecraft
minetest
supertux
0ad
xonotic
teeworlds
scummvm
dosbox
retroarch
mame
ppsspp
pcsx2
duckstation
dolphin-emu
itch
gamehub
minigalaxy
EOF

# 1. apt i Discover (PackageKit) w ogole nie widza tych paczek.
{
  printf '# Notatnik: gry sa wylaczone na tym laptopie (apt i Discover).\n\n'
  for pattern in 'steam*' 'lutris*' 'wine*' 'winetricks*' 'playonlinux*' \
                 'heroic*' 'minecraft*' 'minetest*' 'supertux*' '0ad*' \
                 'xonotic*' 'teeworlds*' 'scummvm*' 'dosbox*' 'retroarch*' \
                 'mame*' 'ppsspp*' 'pcsx2*' 'duckstation*' 'dolphin-emu*' \
                 'itch*' 'gamehub*' 'minigalaxy*' 'flatpak*' 'snapd*'; do
    printf 'Package: %s\nPin: release *\nPin-Priority: -1\n\n' "$pattern"
  done
} | write_conf /etc/apt/preferences.d/50-notatnik-bez-gier

# 2. Druga zapora: nawet recznie sciagnieta paczka .deb nie przejdzie.
write_conf /usr/local/sbin/notatnik-guard 755 <<'GUARD'
#!/bin/bash
# Notatnik: blokada instalacji gier. Uruchamiane przez apt przed dpkg.
set -u
blocked=/etc/notatnik/blocked-games.txt
[ -r "$blocked" ] || exit 0
status=0
while IFS= read -r deb; do
  [ -n "$deb" ] || continue
  base=${deb##*/}
  base=${base%_*.deb}
  base=${base%.deb}
  while IFS= read -r token; do
    [ -n "$token" ] || continue
    case "$base" in
      *"$token"*)
        printf '\n\033[1;31mGry sa wylaczone na tym laptopie.\033[0m\n' >&2
        printf 'To komputer do nauki, wiec "%s" nie zostanie zainstalowany.\n' "$base" >&2
        printf 'Jesli to pomylka, porozmawiaj z opiekunem sprzetu.\n\n' >&2
        status=1
        break
        ;;
    esac
  done <"$blocked"
done
exit "$status"
GUARD

write_conf /etc/apt/apt.conf.d/99-notatnik-guard <<'EOF'
// Notatnik: kazda instalacja paczki przechodzi przez blokade gier.
DPkg::Pre-Install-Pkgs { "/usr/local/sbin/notatnik-guard"; };
EOF

# 3. Co jest juz zainstalowane, usuwamy.
apt_purge steam steam-launcher steam-installer steam-devices lutris wine \
          wine64 winetricks playonlinux heroic-games-launcher \
          minecraft-launcher minetest 0ad supertuxkart supertux xonotic \
          teeworlds flatpak

write_conf /etc/notatnik/README <<'EOF'
Ten laptop jest do nauki.

Gry (Steam, Lutris, Wine, paczki gier) sa zablokowane w apt i w Discover.
Nie da sie ich zainstalowac przez sklep ani przez "sudo apt install".
Jesli szkola zmieni zdanie, opiekun sprzetu usunie:
  /etc/apt/preferences.d/50-notatnik-bez-gier
  /etc/apt/apt.conf.d/99-notatnik-guard
EOF

ok "gry zablokowane (apt + Discover), zainstalowane gry usuniete"

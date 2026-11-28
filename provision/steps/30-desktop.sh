#!/bin/bash
# Krok 3: pulpit. KDE Plasma + Kate, bez zbednych programow.
set -euo pipefail

# shellcheck source=../lib/common.sh
. "$(dirname "${BASH_SOURCE[0]}")/../lib/common.sh"

log "Pulpit: KDE Plasma, Kate i nic wiecej"

if ! pkg_installed plasma-desktop && ! pkg_installed plasma-workspace; then
  log "KDE jeszcze nie ma - instaluje kubuntu-desktop (to potrwa kilka minut)"
  apt_install kubuntu-desktop
else
  ok "KDE Plasma juz jest"
fi

# Jeden edytor tekstu. Kate: wiele notatek naraz, sesje, ten sam silnik co KWrite,
# wiec KWrite nie wnosi nic nowego, a Kate lepiej znosi wiele przedmiotow.
apt_install kate
apt_install_optional kmag

BLOAT="
akregator kaddressbook kmail kontact korganizer ktnef kdepim-addons
akonadi-server akonadi-backend-mysql
dragonplayer juk elisa k3b kamoso kdeconnect ktorrent
kmahjongg kmines kpat ksudoku katomic kblackbox kblocks kbounce kbreakout
kdiamond kfourinline kgoldrunner kigo killbots kiriki kjumpingcube klines
klickety knetwalk kollision kshisen ksirk ksnakeduel kspaceduel ksquares
ktuberling kubrick lskat palapeli picmi konquest kreversi bomber bovo
granatier kapman kolf knavalbattle kteatime konversation hexchat
gnome-games aisleriot mahjongg gnome-mines gnome-sudoku quadrapassel
swell-foop
minetest supertuxkart supertux xonotic teeworlds 0ad
thunderbird
marble kgeography klettres kanagram khangman parley ktouch kalzium
kstars step kwordquiz blinken kbruch kig
"

# shellcheck disable=SC2086
apt_purge $BLOAT

if [ "$KEEP_OFFICE" = 0 ]; then
  apt_purge libreoffice-core libreoffice-writer libreoffice-calc \
            libreoffice-impress libreoffice-draw libreoffice-math \
            libreoffice-gtk3
else
  warn "--keep-office: zostawiam LibreOffice"
fi

# Domyslny edytor tekstu: Kate (tylko jesli system nie ma wlasnego wyboru).
if [ ! -e /etc/xdg/mimeapps.list ]; then
  write_conf /etc/xdg/mimeapps.list <<'EOF'
[Default Applications]
text/plain=kate.desktop
application/x-shellscript=kate.desktop

[Added Associations]
text/plain=kate.desktop;
EOF
fi

# Kate przyjazna dysleksji: wieksza czcionka, zawijanie linii, bez numerow.
skel_write .config/katerc <<'EOF'
[General]
font=Atkinson Hyperlegible,14,-1,5,50,0,0,0,0,0

[Editor]
Dynamic Word Wrap=true
Show Line Numbers=false

[KatePart]
Show Line Numbers=false
EOF

# Nazwa systemu widoczna dla ucznia (ID zostaje "ubuntu", wiec apt dziala dalej).
if [ -f /etc/os-release ] && [ "$DRY_RUN" = 0 ]; then
  if [ ! -f /etc/os-release.dystrybucja ]; then
    cp /etc/os-release /etc/os-release.dystrybucja
  fi
  sed -i 's/^PRETTY_NAME=.*/PRETTY_NAME="Notatnik 3.0.0 (Kubuntu 26.04 LTS)"/' /etc/os-release
fi

write_conf /etc/issue <<'EOF'
Notatnik - laptop szkolny. Notatki: ~/Notatki
EOF

ok "pulpit gotowy (KDE + Kate)"

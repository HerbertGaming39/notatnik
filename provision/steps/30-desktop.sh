#!/bin/bash
# Krok 3: pulpit. KDE Plasma + Kate, bez zbednych programow.
set -euo pipefail

# shellcheck source=../lib/common.sh
. "$(dirname "${BASH_SOURCE[0]}")/../lib/common.sh"

log "Pulpit: KDE Plasma, Kate i nic wiecej"

# Meta-pakiet pulpitu rozni sie miedzy dystrybucjami: Kubuntu ma
# kubuntu-desktop, Debian kde-plasma-desktop. Reszta nazw jest wspolna.
if ! pkg_installed plasma-desktop && ! pkg_installed plasma-workspace; then
  log "KDE jeszcze nie ma - instaluje $(desktop_meta) (to potrwa kilka minut)"
  apt_install "$(desktop_meta)"
else
  ok "KDE Plasma juz jest"
fi

# Dolphin (pliki) i Konsole (terminal) instalujemy jawnie: na Debianie
# minimalny pulpit nie zawsze je ciagnie, a bez nich uczen nie otworzy notatek.
apt_install dolphin konsole

# Jeden edytor tekstu: Kate (wielu notatek naraz, sesje po crashu).
# KWrite to ten sam silnik, wiec drugi edytor to tylko balast - leci precz.
apt_install kate
apt_purge kwrite

# Menedzer plikow zostaje Dolphin (KDE, bez ciagniecia GNOME i GTK).
# Poza tym nic: uczen ma pisac notatki, nie klikac po programach.
BLOAT="
# poczta, kontakty, kalendarz, notatki KDE (Kontact i spolka)
akregator kaddressbook kmail kontact korganizer knotes ktnef
kdepim-addons kdepim-runtime merkuro kalendar calindori zanshin
akonadi-server akonadi-backend-mysql
# odtwarzacze i obrobka mediow
dragonplayer juk elisa k3b kamoso ktorrent
vlc celluloid totem rhythmbox mpv smplayer parole
xine-ui audacious clementine strawberry kaffeine kmplayer ffmpegthumbs
# komunikatory i drobnica
kdeconnect konversation hexchat kteatime
# gry
kmahjongg kmines kpat ksudoku katomic kblackbox kblocks kbounce kbreakout
kdiamond kfourinline kgoldrunner kigo killbots kiriki kjumpingcube klines
klickety knetwalk kollision kshisen ksirk ksnakeduel kspaceduel ksquares
ktuberling kubrick lskat palapeli picmi konquest kreversi bomber bovo
granatier kapman kolf knavalbattle
gnome-games aisleriot mahjongg gnome-mines gnome-sudoku quadrapassel
swell-foop
minetest supertuxkart supertux xonotic teeworlds 0ad
thunderbird
# edukacyjne zapchajdziury
marble kgeography klettres kanagram khangman parley ktouch kalzium
kstars step kwordquiz blinken kbruch kig
# zbedne narzedzia KDE
kget krfb krdc partitionmanager skanlite kwalletmanager
kgpg kleopatra khelpcenter plasma-welcome kfind kmouth kmousetool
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

# PDF i zdjecia: uczen dostaje materialy jako PDF-y i zdjecia z telefonu.
# Okular czyta PDF-y (i drukuje je), Gwenview oglada i drukuje zdjecia. Oba
# otwieraja sie z Dolphina dwuklikiem. Spectacle jest silnikiem PrintScreenu
# i jedynym dodatkiem w menu obok nich.
apt_install okular gwenview spectacle
apt_purge ark kmag

# Drukowanie: CUPS, sterowniki i panel Drukarki w Ustawieniach systemu.
# printer-driver-cups-pdf daje drukarke "PDF", czyli zapis notatki do pliku.
apt_install cups print-manager printer-driver-gutenprint \
            printer-driver-cups-pdf
# cups-browsed tylko gdy jest w repozytorium: bez niego drukarki sieciowe
# dodaje sie recznie po adresie, wiec jego brak nie psuje drukowania.
apt_install_optional cups-browsed
svc_on cups.service
svc_on cups-browsed.service

# PrintScreen robi zrzut ekranu. Plasma 6 nie ma juz KHotkeys (usuniete w 6.1),
# wiec skrot ustawiamy tam, gdzie Plasma 6 go czyta - w KGlobalAccel.
# Print = okno Spectacle z wyborem trybu, Shift+Print = caly pulpit od razu,
# Meta+Shift+Print = zaznaczony fragment.
skel_write .config/kglobalshortcutsrc <<'EOF'
[org.kde.spectacle.desktop]
ActiveWindowScreenShot=Meta+Print,Meta+Print,Capture Active Window
FullScreenScreenShot=Shift+Print,Shift+Print,Capture Entire Desktop
RectangularRegionScreenShot=Meta+Shift+Print,Meta+Shift+Print,Capture Rectangular Region
_k_friendly_name=Spectacle
_launch=Print,Print,Launch Spectacle
EOF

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

# Nazwa systemu widoczna dla ucznia (ID zostaje bez zmian, wiec apt dziala dalej).
case "$DISTRO" in
  debian) system_name="Debian 13" ;;
  *) system_name="Kubuntu 26.04 LTS" ;;
esac
if [ -f /etc/os-release ] && [ "$DRY_RUN" = 0 ]; then
  if [ ! -f /etc/os-release.dystrybucja ]; then
    cp /etc/os-release /etc/os-release.dystrybucja
  fi
  sed -i "s/^PRETTY_NAME=.*/PRETTY_NAME=\"Notatnik $NOTATNIK_VERSION ($system_name)\"/" /etc/os-release
fi

write_conf /etc/issue <<'EOF'
Notatnik - laptop szkolny. Notatki: ~/Notatki
EOF

ok "pulpit gotowy (KDE + Kate)"

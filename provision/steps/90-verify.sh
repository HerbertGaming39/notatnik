#!/bin/bash
# Krok 7: sprawdzenie, czy laptop naprawde jest taki, jak ma byc.
set -uo pipefail

# shellcheck source=../lib/common.sh
. "$(dirname "${BASH_SOURCE[0]}")/../lib/common.sh"

fails=0

check() {
  local label="$1"
  shift
  if "$@" >/dev/null 2>&1; then
    ok "$label"
  else
    printf '    %sBRAK%s %s\n' "$C_YELLOW" "$C_RESET" "$label"
    fails=$((fails + 1))
  fi
}

no_snapd()        { ! pkg_installed snapd; }
no_snap_dir()     { [ ! -d /snap ]; }
snap_pinned()     { grep -q 'Pin-Priority: -1' /etc/apt/preferences.d/00-notatnik-bez-snapa 2>/dev/null; }
no_sound_module() { [ -z "$(lsmod 2>/dev/null | awk '$1 ~ /^snd/ {print $1}')" ]; }
sound_blocked()   { grep -q 'install snd_hda_intel /bin/true' /etc/modprobe.d/99-notatnik-cisza.conf 2>/dev/null; }
kde_present()     { pkg_installed plasma-desktop || pkg_installed plasma-workspace; }
terminal_present() { pkg_installed konsole; }
kate_present()    { pkg_installed kate; }
single_editor()   { pkg_installed kate && ! pkg_installed kwrite; }
no_pim()          { ! pkg_installed kmail && ! pkg_installed kontact && ! pkg_installed akonadi-server; }
no_media()        { ! pkg_installed elisa && ! pkg_installed dragonplayer && ! pkg_installed vlc && ! pkg_installed juk; }
no_magnifier()    { ! pkg_installed kmag; }
pdf_ready()       { pkg_installed okular; }
photos_ready()    { pkg_installed gwenview; }
print_ready()     { pkg_installed cups && pkg_installed print-manager; }
print_service()   { systemctl is-enabled cups.service >/dev/null 2>&1; }
screenshot_key()  { grep -q '^_launch=Print' "${TARGET_HOME:-/etc/skel}/.config/kglobalshortcutsrc" 2>/dev/null; }
files_present()   { pkg_installed dolphin; }
localsend_ready() { pkg_installed localsend; }
games_pinned()    { grep -q 'Package: steam\*' /etc/apt/preferences.d/50-notatnik-bez-gier 2>/dev/null; }
guard_ready()     { [ -x /usr/local/sbin/notatnik-guard ]; }
guard_hooked()    { grep -q 'notatnik-guard' /etc/apt/apt.conf.d/99-notatnik-guard 2>/dev/null; }
tlp_enabled()     { systemctl is-enabled tlp.service >/dev/null 2>&1; }
quiet_service()   { [ -f /etc/systemd/system/notatnik-cichy-wentylator.service ]; }
app_works()       { [ -x /usr/local/bin/notatnik ] && /usr/local/bin/notatnik --selftest; }
app_autostarts()  { [ -f /etc/xdg/autostart/notatnik.desktop ]; }
app_in_menu()     { [ -f /usr/share/applications/notatnik.desktop ]; }
notes_folder()    { [ -d "${TARGET_HOME:-/etc/skel}/Notatki" ]; }

log "Sprawdzenie systemu"

check "snapd nie jest zainstalowany" no_snapd
check "katalog /snap nie istnieje" no_snap_dir
check "snap zablokowany w apt" snap_pinned
check "zaden modul dzwieku nie jest zaladowany" no_sound_module
check "karta dzwiekowa zablokowana na stale" sound_blocked
check "KDE Plasma jest" kde_present
check "terminal Konsole jest" terminal_present
check "Kate jest jedynym edytorem" single_editor
check "nie ma poczty, kontaktow ani Akonadi" no_pim
check "nie ma odtwarzaczy mediow" no_media
check "nie ma lupy ekranowej" no_magnifier
check "Dolphin jest menedzerem plikow" files_present
check "LocalSend wysyla pliki z telefonu" localsend_ready
check "PDF-y otwieraja sie w Okularze" pdf_ready
check "zdjecia otwieraja sie w Gwenview" photos_ready
check "drukowanie jest (CUPS + Drukarki)" print_ready
check "usluga drukowania wlaczona" print_service
check "PrintScreen robi zrzut ekranu" screenshot_key
check "Steam i gry zablokowane w apt/Discover" games_pinned
check "blokada gier gotowa" guard_ready
check "blokada gier podpieta pod apt" guard_hooked
check "TLP (cichy wentylator) wlaczony" tlp_enabled
check "usluga cichego wentylatora jest" quiet_service
check "aplikacja Notatnik dziala" app_works
check "Notatnik startuje z pulpitem" app_autostarts
check "Notatnik jest w menu" app_in_menu
check "folder ~/Notatki istnieje" notes_folder

if [ "$fails" -gt 0 ]; then
  printf '\n%s%d sprawdzen nie przeszlo.%s Zajrzyj wyzej, opisz to w zgloszeniu.\n' \
    "$C_YELLOW" "$fails" "$C_RESET"
  exit 1
fi

ok "wszystkie sprawdzenia przeszly"

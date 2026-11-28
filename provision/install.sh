#!/bin/bash
# Instalator zestawu Notatnik: Debian albo Kubuntu z KDE na laptopa szkolnego.
#
# Uzycie:
#   sudo ./install.sh                  # pelna instalacja na zainstalowanym systemie
#   sudo ./install.sh --dry-run        # pokaz, co zostanie zrobione
#   sudo ./install.sh --in-chroot      # w srodowisku budowania obrazu
#   sudo ./install.sh --apps-only      # tylko aplikacja Notatnik
#
# Krok po kroku: snap, dzwiek, pulpit, LocalSend, gry, cichy wentylator, aplikacja.
set -euo pipefail

REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
export REPO_ROOT

# shellcheck source=lib/common.sh
. "$REPO_ROOT/provision/lib/common.sh"

NOTATNIK_VERSION=$(cat "$REPO_ROOT/VERSION" 2>/dev/null || echo "0.0.0")

usage() {
  cat <<EOF
Notatnik $NOTATNIK_VERSION - Debian albo Kubuntu z KDE na laptopa szkolnego

  sudo $0 [opcje]

Opcje:
  --dry-run        pokaz plan, nic nie zmieniaj
  --in-chroot      instalacja w obrazie (bez konta uzytkownika i bez startu uslug)
  --apps-only      tylko aplikacja do notatek
  --keep-office    zostaw LibreOffice
  --no-quiet-fan   nie zmieniaj ustawien wentylatora i zasilania
  -h, --help       ta pomoc
  --version        wersja

Co robi instalator:
  * rozpoznaje dystrybucje (Debian 13 albo Kubuntu 26.04) i wybiera wlasciwy
    meta-pakiet pulpitu KDE,
  * usuwa snap i blokuje jego powrot (zostaje tylko apt),
  * wylacza karte dzwiekowa, PipeWire, PulseAudio i dzwonek konsoli,
  * zostawia KDE Plasma, Kate i applications do notatek, reszte zbednych
    programow usuwa,
  * dodaje LocalSend (pliki miedzy telefonem a laptopem po WiFi),
  * blokuje Steam, Lutris, Wine i paczki gier (apt + Discover),
  * ustawia cichy wentylator (TLP, bez turbo, bez indeksowania plikow),
  * instaluje Notatnik: notatki zapisuja sie same w ~/Notatki/<Przedmiot>/.
EOF
}

while [ "$#" -gt 0 ]; do
  case "$1" in
    --dry-run) DRY_RUN=1 ;;
    --in-chroot) IN_CHROOT=1 ;;
    --apps-only) APPS_ONLY=1 ;;
    --keep-office) KEEP_OFFICE=1 ;;
    --no-quiet-fan) QUIET_FAN=0 ;;
    -h|--help) usage; exit 0 ;;
    --version) echo "Notatnik $NOTATNIK_VERSION"; exit 0 ;;
    *) die "nieznana opcja: $1 (uzyj --help)" ;;
  esac
  shift
done

need_root

if [ ! -r /etc/os-release ]; then
  die "to nie wyglada na Ubuntu/Kubuntu (brak /etc/os-release)"
fi
# shellcheck disable=SC1091
. /etc/os-release
case "${ID:-}${ID_LIKE:-}" in
  *ubuntu*|*debian*) : ;;
  *) warn "to nie Debian ani Ubuntu (ID=${ID:-?}); instaluje dalej, ale na wlasna odpowiedzialnosc" ;;
esac

# Konto, ktorego dotycza ustawienia (przy "sudo ./install.sh" to wlasciciel sudo).
if [ "$IN_CHROOT" = 0 ] && [ -n "${SUDO_USER:-}" ] && [ "$SUDO_USER" != root ]; then
  TARGET_USER="$SUDO_USER"
  TARGET_HOME=$(getent passwd "$SUDO_USER" | cut -d: -f6)
  TARGET_UID=$(id -u "$SUDO_USER")
  TARGET_GID=$(id -g "$SUDO_USER")
fi

log "Notatnik $NOTATNIK_VERSION - instalacja na ${PRETTY_NAME:-system}"
ok "dystrybucja: $DISTRO (pulpit: $(desktop_meta))"
[ "$DRY_RUN" = 1 ] && warn "tryb --dry-run: nic nie zostanie zmienione"
[ -n "$TARGET_USER" ] && ok "konto uzytkownika: $TARGET_USER ($TARGET_HOME)"

# Flagi i konto musza trafic do krokow, ktore sa osobnymi procesami.
export DRY_RUN IN_CHROOT QUIET_FAN KEEP_OFFICE APPS_ONLY DISTRO \
       TARGET_HOME TARGET_USER TARGET_UID TARGET_GID

if [ "$APPS_ONLY" = 0 ]; then
  for step in 10-snap 20-audio 30-desktop 35-localsend 40-games 50-fan; do
    log "krok: $step"
    bash "$REPO_ROOT/provision/steps/$step.sh"
  done
else
  warn "tryb --apps-only: pomijam system, instaluje tylko Notatnik"
fi

log "krok: 60-notes"
bash "$REPO_ROOT/provision/steps/60-notes.sh"

if [ "$DRY_RUN" = 1 ]; then
  warn "tryb --dry-run: pomijam sprawdzenie systemu (nic nie zostalo zmienione)"
else
  log "sprawdzam efekt"
  bash "$REPO_ROOT/provision/steps/90-verify.sh"
fi

printf '\n%sNotatnik %s gotowy.%s\n' "$C_GREEN" "$NOTATNIK_VERSION" "$C_RESET"
cat <<'EOF'

Co dalej:
  * Notatnik otwiera sie sam po zalogowaniu (menu Start -> Notatnik).
  * Notatki sa w ~/Notatki/<Przedmiot>/RRRR-MM-DD.txt, kopie w ~/Notatki/.kopie.
  * Nowy przedmiot dodajesz przyciskiem "+ Przedmiot".
  * Po restarcie dziala juz cichy wentylator (TLP) i brak dzwieku.
EOF

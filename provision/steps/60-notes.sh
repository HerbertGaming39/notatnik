#!/bin/bash
# Krok 6: aplikacja Notatnik. Notatki zapisuja sie same w ~/Notatki/<Przedmiot>/.
set -euo pipefail

# shellcheck source=../lib/common.sh
. "$(dirname "${BASH_SOURCE[0]}")/../lib/common.sh"

NOTATNIK_VERSION=$(cat "$REPO_ROOT/VERSION" 2>/dev/null || echo "0.0.0")

log "Notatnik $NOTATNIK_VERSION: instaluje aplikacje do notatek"

find_qt() {
  local candidate
  for candidate in python3-pyqt6 python3-pyqt5; do
    if apt-cache show "$candidate" >/dev/null 2>&1; then
      printf '%s\n' "$candidate"
      return 0
    fi
  done
  return 1
}

QT_PKG=$(find_qt || true)
if [ -z "$QT_PKG" ]; then
  if [ "$DRY_RUN" = 1 ]; then
    QT_PKG=python3-pyqt6
    warn "brak listy pakietow w --dry-run: zakladam $QT_PKG"
  else
    log "lista pakietow jest pusta - robie apt update"
    DEBIAN_FRONTEND=noninteractive apt-get update -q
    QT_PKG=$(find_qt || true)
    [ -n "$QT_PKG" ] || die "brak Qt dla Pythona w repozytorium (python3-pyqt6)"
  fi
fi
apt_install "$QT_PKG"

# Czcionka dla dysleksji - jesli jest w repozytorium.
apt_install_optional fonts-atkinson-hyperlegible fonts-open-dyslexic

run install -D -m 755 "$REPO_ROOT/app/notatnik.py" /usr/lib/notatnik/notatnik.py

write_conf /usr/local/bin/notatnik 755 <<'LAUNCH'
#!/bin/sh
# Notatnik - notatki, ktore zapisuja sie same.
exec /usr/bin/python3 /usr/lib/notatnik/notatnik.py "$@"
LAUNCH

run install -D -m 644 "$REPO_ROOT/app/notatnik.desktop" \
  /usr/share/applications/notatnik.desktop
run install -D -m 644 "$REPO_ROOT/app/notatnik-autostart.desktop" \
  /etc/xdg/autostart/notatnik.desktop

# Ustawienia domyslne: duzy tekst, cieply papier, autozapis po 4 s.
skel_write .config/notatnik/notatnik.conf <<'EOF'
[notatnik]
root = ~/Notatki
autosave_seconds = 4
font_family =
font_size = 15
line_height = 160
letter_spacing = 0.4
background = #FCF8EC
foreground = #1A1A1A
backups = 20
EOF

make_user_dir "Notatki"
make_user_dir "Notatki/Inne"
make_user_dir "Notatki/.kopie"

if [ "$DRY_RUN" = 0 ]; then
  update-desktop-database /usr/share/applications >/dev/null 2>&1 || true
  if ! /usr/bin/python3 /usr/lib/notatnik/notatnik.py --selftest >/dev/null; then
    die "aplikacja Notatnik nie przeszla testu wlasnego"
  fi
fi

ok "Notatnik zainstalowany (autostart + menu Start)"

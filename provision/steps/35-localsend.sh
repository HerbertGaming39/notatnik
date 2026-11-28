#!/bin/bash
# Krok 3b: LocalSend. Notatki, zdjecia i PDF-y leca miedzy telefonem a laptopem
# po WiFi - bez kabla, bez konta i bez chmury.
set -euo pipefail

# shellcheck source=../lib/common.sh
. "$(dirname "${BASH_SOURCE[0]}")/../lib/common.sh"

LOCALSEND_API="https://api.github.com/repos/localsend/localsend/releases/latest"

log "LocalSend: pliki miedzy laptopem a telefonem po WiFi"

if pkg_installed localsend; then
  ok "LocalSend juz jest"
  exit 0
fi

# LocalSend nie ma w repozytorium Ubuntu, wiec bierzemy oficjalny .deb z GitHuba.
case "$(dpkg --print-architecture 2>/dev/null || echo amd64)" in
  amd64) arch_tag="x86-64" ;;
  arm64) arch_tag="arm-64" ;;
  *)
    warn "nieznana architektura - pomijam LocalSend"
    exit 0
    ;;
esac

if [ "$DRY_RUN" = 1 ]; then
  printf '    [dry-run] pobierz LocalSend-*-linux-%s.deb (%s) i zainstaluj\n' \
    "$arch_tag" "$LOCALSEND_API"
  exit 0
fi

apt_install curl ca-certificates

latest=$(curl -fsSL --retry 3 "$LOCALSEND_API" 2>/dev/null \
  | grep -oE 'https://[^"]*-linux-'"$arch_tag"'\.deb' | head -n 1 || true)
if [ -z "$latest" ]; then
  warn "brak najnowszego wydania LocalSend na GitHubie - pomijam (zainstaluj pozniej recznie)"
  exit 0
fi

tmp=$(mktemp -d) || exit 1
trap 'rm -rf "$tmp"' EXIT

log "pobieram $(basename "$latest")"
if ! curl -fL --retry 3 -o "$tmp/localsend.deb" "$latest"; then
  warn "nie udalo sie pobrac LocalSend - pomijam"
  exit 0
fi

if ! DEBIAN_FRONTEND=noninteractive apt-get install -y -q "$tmp/localsend.deb"; then
  warn "instalacja LocalSend nie powiodla sie - pomijam"
  exit 0
fi

pkg_installed localsend || die "LocalSend nie zainstalowal sie"
ok "LocalSend gotowy (menu Start -> LocalSend)"

# shellcheck shell=bash
# Wspolne funkcje instalatora Notatnik.
# Plik jest wczytywany przez provision/install.sh, nie uruchamiany osobno.

DRY_RUN=${DRY_RUN:-0}
IN_CHROOT=${IN_CHROOT:-0}
QUIET_FAN=${QUIET_FAN:-1}
KEEP_OFFICE=${KEEP_OFFICE:-0}
APPS_ONLY=${APPS_ONLY:-0}

TARGET_HOME=${TARGET_HOME:-}
TARGET_USER=${TARGET_USER:-}
TARGET_UID=${TARGET_UID:-0}
TARGET_GID=${TARGET_GID:-0}

# Zestaw dziala na dwoch dystrybucjach: Kubuntu i Debian. Oba maja apt, KDE
# i te same nazwy paczek - rozni sie tylko meta-pakiet pulpitu.
# OS_RELEASE mozna podmienic, zeby sprawdzic wykrywanie bez drugiego systemu.
OS_RELEASE=${OS_RELEASE:-/etc/os-release}

detect_distro() {
  local id="" like=""
  if [ -r "$OS_RELEASE" ]; then
    id=$(sed -n 's/^ID=//p' "$OS_RELEASE" | tr -d '"' | head -n 1)
    like=$(sed -n 's/^ID_LIKE=//p' "$OS_RELEASE" | tr -d '"' | head -n 1)
  fi
  case "$id" in
    ubuntu) printf 'ubuntu'; return 0 ;;
    debian) printf 'debian'; return 0 ;;
  esac
  case "$like" in
    *ubuntu*) printf 'ubuntu' ;;
    *debian*) printf 'debian' ;;
    *) printf 'other' ;;
  esac
}

DISTRO=${DISTRO:-$(detect_distro)}
NOTATNIK_VERSION=${NOTATNIK_VERSION:-$(cat "${REPO_ROOT:-.}/VERSION" 2>/dev/null || echo "0.0.0")}

# Kubuntu instaluje sie z kubuntu-desktop, Debian z kde-plasma-desktop
# (minimalny pulpit: Plasma, Dolphin, Kate, Ustawienia systemu).
desktop_meta() {
  case "$DISTRO" in
    debian) printf 'kde-plasma-desktop' ;;
    *) printf 'kubuntu-desktop' ;;
  esac
}

if [ -t 1 ]; then
  C_RESET=$'\033[0m'
  C_BOLD=$'\033[1m'
  C_GREEN=$'\033[32m'
  C_YELLOW=$'\033[33m'
  C_RED=$'\033[31m'
else
  C_RESET=""; C_BOLD=""; C_GREEN=""; C_YELLOW=""; C_RED=""
fi

log()  { printf '%s==>%s %s\n' "$C_BOLD" "$C_RESET" "$*"; }
ok()   { printf '    %sok%s  %s\n' "$C_GREEN" "$C_RESET" "$*"; }
warn() { printf '    %s!%s   %s\n' "$C_YELLOW" "$C_RESET" "$*"; }
die()  { printf '%s!!%s %s\n' "$C_RED" "$C_RESET" "$*" >&2; exit 1; }

have() { command -v "$1" >/dev/null 2>&1; }

need_root() {
  [ "$(id -u)" = 0 ] || die "Uruchom jako root: sudo $0"
}

# Wykonuje polecenie albo tylko je pokazuje (--dry-run).
run() {
  if [ "$DRY_RUN" = 1 ]; then
    printf '    [dry-run] %s\n' "$*"
    return 0
  fi
  "$@"
}

# Zapisuje plik z tresci podanej na stdin.
#   write_conf /sciezka/plik [tryb] <<'EOF' ... EOF
write_conf() {
  local path="$1" mode="${2:-644}" tmp
  if [ "$DRY_RUN" = 1 ]; then
    printf '    [dry-run] zapis %s\n' "$path"
    cat >/dev/null
    return 0
  fi
  tmp=$(mktemp) || return 1
  cat >"$tmp"
  install -D -m "$mode" "$tmp" "$path"
  rm -f "$tmp"
}

pkg_installed() {
  [ "$(dpkg-query -W -f='${Status}' "$1" 2>/dev/null || true)" = "install ok installed" ]
}

apt_install() {
  [ "$#" -gt 0 ] || return 0
  log "instaluje: $*"
  if [ "$DRY_RUN" = 1 ]; then
    printf '    [dry-run] apt-get install %s\n' "$*"
    return 0
  fi
  DEBIAN_FRONTEND=noninteractive apt-get install -y -q \
    -o Dpkg::Options::=--force-confdef \
    -o Dpkg::Options::=--force-confold "$@"
}

# Instaluje pakiet tylko jesli jest w repozytorium; brak nie przerywa instalacji.
apt_install_optional() {
  local pkg
  for pkg in "$@"; do
    if apt-cache show "$pkg" >/dev/null 2>&1; then
      apt_install "$pkg" || warn "nie udalo sie zainstalowac $pkg"
    else
      warn "brak w repozytorium: $pkg (pomijam)"
    fi
  done
}

# Pakiety, ktorych nie wolno zabrac przy okazji usuwania czegos innego.
# Bez tego "zero bloatu" moze pewnego dnia usunac pol pulpitu.
PROTECTED_PKGS='^(plasma-|kwin-|kdeplasma-|dolphin$|kate$|sddm$|systemsettings$|powerdevil$|xdg-desktop-portal|network-manager$|konsole$|discover$)'

# Co apt naprawde usunalby razem z podanymi pakietami (symulacja).
apt_would_remove() {
  apt-get -s purge -q "$@" 2>/dev/null | awk '/^Remv /{print $2}'
}

# Usuwa jeden pakiet, ale tylko jesli nie pociagnie za soba pulpitu.
apt_purge_one() {
  local pkg="$1"
  if apt_would_remove "$pkg" | grep -Eq "$PROTECTED_PKGS"; then
    warn "pomijam $pkg - zabralby czesc pulpitu KDE"
    return 0
  fi
  log "usuwam: $pkg"
  DEBIAN_FRONTEND=noninteractive apt-get purge -y -q \
    -o Dpkg::Options::=--force-confdef \
    -o Dpkg::Options::=--force-confold "$pkg" \
    || warn "nie udalo sie usunac $pkg"
}

# Usuwa tylko te pakiety z listy, ktore sa naprawde zainstalowane.
apt_purge() {
  local pkg present=()
  for pkg in "$@"; do
    pkg_installed "$pkg" && present+=("$pkg")
  done
  [ "${#present[@]}" -gt 0 ] || return 0
  if [ "$DRY_RUN" = 1 ]; then
    printf '    [dry-run] apt-get purge %s\n' "${present[*]}"
    return 0
  fi
  if apt_would_remove "${present[@]}" | grep -Eq "$PROTECTED_PKGS"; then
    warn "cala lista ruszylaby pulpit KDE - usuwam pakiet po pakiecie"
    for pkg in "${present[@]}"; do
      apt_purge_one "$pkg"
    done
    return 0
  fi
  log "usuwam: ${present[*]}"
  DEBIAN_FRONTEND=noninteractive apt-get purge -y -q \
    -o Dpkg::Options::=--force-confdef \
    -o Dpkg::Options::=--force-confold "${present[@]}"
}

# Wylacza usluge systemowa i nie pozwala jej wrocic.
mask_unit() {
  local unit="$1"
  if [ "$DRY_RUN" = 1 ]; then
    printf '    [dry-run] mask %s\n' "$unit"
    return 0
  fi
  if [ -d /run/systemd/system ]; then
    systemctl stop "$unit" >/dev/null 2>&1 || true
  fi
  mkdir -p /etc/systemd/system
  ln -sf /dev/null "/etc/systemd/system/$unit"
}

# To samo dla uslug uzytkownika (dzwiek, indeksowanie plikow).
mask_user_unit() {
  local unit="$1"
  if [ "$DRY_RUN" = 1 ]; then
    printf '    [dry-run] mask --user %s\n' "$unit"
    return 0
  fi
  mkdir -p /etc/systemd/user
  ln -sf /dev/null "/etc/systemd/user/$unit"
}

svc_on() {
  local unit="$1"
  if [ "$DRY_RUN" = 1 ]; then
    printf '    [dry-run] enable %s\n' "$unit"
    return 0
  fi
  systemctl enable "$unit" >/dev/null 2>&1 || warn "nie udalo sie wlaczyc $unit"
  if [ -d /run/systemd/system ]; then
    systemctl start "$unit" >/dev/null 2>&1 || true
  fi
}

chown_target() {
  [ "$DRY_RUN" = 1 ] && return 0
  [ "$TARGET_UID" != 0 ] || return 0
  chown "$TARGET_UID:$TARGET_GID" "$1" 2>/dev/null || true
}

# Plik konfiguracyjny dla nowych kont i (jesli instalator uruchomil czlowiek)
# takze dla konta, z ktorego uruchomiono sudo.
#   skel_write .config/plik <<'EOF' ... EOF
skel_write() {
  local rel="$1" tmp
  if [ "$DRY_RUN" = 1 ]; then
    printf '    [dry-run] /etc/skel/%s\n' "$rel"
    cat >/dev/null
    return 0
  fi
  tmp=$(mktemp) || return 1
  cat >"$tmp"
  install -D -m 644 "$tmp" "/etc/skel/$rel"
  if [ -n "$TARGET_HOME" ] && [ -d "$TARGET_HOME" ]; then
    install -D -m 644 "$tmp" "$TARGET_HOME/$rel"
    chown_target "$TARGET_HOME/$rel"
  fi
  rm -f "$tmp"
}

# Katalog w domu ucznia (albo w /etc/skel, gdy nie ma jeszcze konta).
make_user_dir() {
  local rel="$1" dir
  dir="${TARGET_HOME:-/etc/skel}/$rel"
  run mkdir -p "$dir"
  chown_target "$dir"
}

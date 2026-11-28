#!/bin/bash
# Krok 5: cichy laptop. Mniej ciepla, wolniejszy wentylator, dluzej na baterii.
set -euo pipefail

# shellcheck source=../lib/common.sh
. "$(dirname "${BASH_SOURCE[0]}")/../lib/common.sh"

log "Wentylator: tryb cichy"

if [ "$QUIET_FAN" = 1 ]; then
  apt_install tlp tlp-rdw
  mask_unit power-profiles-daemon.service

  write_conf /etc/tlp.d/50-notatnik.conf <<'EOF'
# Notatnik: laptop ma byc cichy i chlodny, nie najszybszy.
# To jest swiadoma wymiana: mniej turbo = mniej ciepla = cichszy wentylator.
CPU_SCALING_GOVERNOR_ON_AC=powersave
CPU_SCALING_GOVERNOR_ON_BAT=powersave
CPU_ENERGY_PERF_POLICY_ON_AC=power
CPU_ENERGY_PERF_POLICY_ON_BAT=power
CPU_BOOST_ON_AC=0
CPU_BOOST_ON_BAT=0
PLATFORM_PROFILE_ON_AC=low-power
PLATFORM_PROFILE_ON_BAT=low-power
RUNTIME_PM_ON_AC=auto
RUNTIME_PM_ON_BAT=auto
SATA_LINKPWR_ON_AC=med_power_with_dipm
SATA_LINKPWR_ON_BAT=med_power_with_dipm
WIFI_PWR_ON_AC=on
WIFI_PWR_ON_BAT=on
EOF

  # Intel: dodatkowo wylaczone turbo (najwieksze zrodlo halasu w tanich laptopach).
  write_conf /usr/local/sbin/notatnik-cichy-wentylator 755 <<'EOF'
#!/bin/sh
# Notatnik: wylacza turbo Intel P-state (mniej ciepla, cichszy wentylator).
if [ -w /sys/devices/system/cpu/intel_pstate/no_turbo ]; then
  echo 1 >/sys/devices/system/cpu/intel_pstate/no_turbo 2>/dev/null || true
fi
# AMD: profil platformy "low-power", jesli firmware go zna.
if [ -w /sys/firmware/acpi/platform_profile ]; then
  echo low-power >/sys/firmware/acpi/platform_profile 2>/dev/null || true
fi
exit 0
EOF

  write_conf /etc/systemd/system/notatnik-cichy-wentylator.service <<'EOF'
[Unit]
Description=Notatnik: cichy wentylator (bez turbo)
After=multi-user.target

[Service]
Type=oneshot
ExecStart=/usr/local/sbin/notatnik-cichy-wentylator
RemainAfterExit=yes

[Install]
WantedBy=multi-user.target
EOF

  svc_on notatnik-cichy-wentylator.service
  svc_on tlp.service
else
  warn "--no-quiet-fan: zostawiam ustawienia zasilania bez zmian"
fi

if grep -qi 'GenuineIntel' /proc/cpuinfo 2>/dev/null; then
  apt_install thermald
  svc_on thermald.service
else
  ok "nie Intel - thermald nie jest potrzebny"
fi

# Indeksowanie plikow w tle grzeje dysk i procesor, a do notatek jest zbedne.
mask_unit baloo_file.service
mask_user_unit baloo_file.service
mask_user_unit baloo_file_extractor.service
skel_write .config/baloofilerc <<'EOF'
[Basic Settings]
Indexing-Enabled=false
EOF

# WiFi: oszczedzanie energii bez rozlaczania (Kubuntu ma to domyslnie, ale
# ustawiamy jawnie, zeby siec nie znikala na baterii).
write_conf /etc/NetworkManager/conf.d/99-notatnik-wifi.conf <<'EOF'
[connection]
wifi.powersave = 3
EOF

ok "cichy wentylator i oszczedzanie energii ustawione"

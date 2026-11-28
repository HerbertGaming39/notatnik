#!/bin/bash
# Krok 2: cisza. Zadnej karty dzwiekowej, zadnego PipeWire, zadnego piszczenia.
set -euo pipefail

# shellcheck source=../lib/common.sh
. "$(dirname "${BASH_SOURCE[0]}")/../lib/common.sh"

log "Dzwiek: wylaczam karte dzwiekowa i serwery dzwieku"

for unit in pipewire.service pipewire.socket pipewire-pulse.service \
            pipewire-pulse.socket wireplumber.service pulseaudio.service \
            pulseaudio.socket; do
  mask_unit "$unit"
  mask_user_unit "$unit"
done

apt_purge pulseaudio pulseaudio-utils pipewire pipewire-bin pipewire-pulse \
          pipewire-audio wireplumber alsa-utils pavucontrol kmix plasma-pa

write_conf /etc/modprobe.d/99-notatnik-cisza.conf <<'EOF'
# Notatnik: laptop jest cichy. Karta dzwiekowa nie jest w ogole ladowana,
# wiec zaden program nie ma jak zagrac dzwieku.
blacklist snd
blacklist snd_hda_intel
blacklist snd_hda_codec_hdmi
blacklist snd_hda_codec_realtek
blacklist snd_hda_codec_generic
blacklist snd_usb_audio
blacklist snd_pcm
blacklist snd_timer
blacklist snd_seq
blacklist soundcore
blacklist pcspkr
blacklist snd_pcsp
install snd /bin/true
install snd_hda_intel /bin/true
install snd_usb_audio /bin/true
install pcspkr /bin/true
install snd_pcsp /bin/true
EOF

# Dzwonek konsoli.
if [ -f /etc/inputrc ]; then
  if ! grep -q '^set bell-style none' /etc/inputrc; then
    if [ "$DRY_RUN" = 1 ]; then
      printf '    [dry-run] dopisalbym "set bell-style none" do /etc/inputrc\n'
    else
      printf '\n# Notatnik: bez piszczenia\nset bell-style none\n' >>/etc/inputrc
    fi
  fi
fi

write_conf /etc/profile.d/99-notatnik-cisza.sh <<'EOF'
# Notatnik: terminal nie piszczy.
[ -t 1 ] && setterm --blength 0 2>/dev/null
true
EOF

ok "dzwiek wylaczony (moduly jadra, uslugi i dzwonek)"

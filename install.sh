#!/bin/bash
# Wygodny start z katalogu repozytorium: sudo bash install.sh
set -euo pipefail
exec bash "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/provision/install.sh" "$@"

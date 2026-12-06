#!/bin/bash
# Test de nebula-system (outils du système en C++) sur de faux PC, sans rien toucher au vrai :
#  - autotune : portable Radeon 8 Go, puis PC fixe NVIDIA sans pilote 32 Go, puis machine
#    virtuelle (rapport JSON, zram, swappiness, GameMode, Wi-Fi) ;
#  - autotune-session : journal écrit dans le dossier d'état de l'utilisateur ;
#  - appel par lien symbolique (comme /usr/lib/nebula/autotune) et commandes inconnues refusées.
# Usage : system-test.sh <chemin de nebula-system>
set -euo pipefail
BIN=$(readlink -f "${1:?chemin de nebula-system}")
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
fail() { echo "✗ $*"; exit 1; }
command -v python3 >/dev/null || { apt-get install -y -qq --no-install-recommends python3-minimal >/dev/null; }
json() { python3 -c 'import json,sys; v=json.load(open(sys.argv[1]))[sys.argv[2]]; print(json.dumps(v))' "$1" "$2"; }

# faux PC : fake <dossier> <Mo de RAM> <portable 0|1> <fournisseur GPU 0x…> [vendeur DMI]
fake() {
	local R=$1 ram=$2 laptop=$3 gpu=$4 dmi=${5:-}
	mkdir -p "$R/proc" "$R/sys/class/power_supply" "$R/sys/bus/pci/devices/0000:03:00.0/drm/card1" "$R/sys/class/dmi/id"
	printf 'MemTotal:       %s kB\nMemFree:        1000 kB\n' "$((ram * 1024))" >"$R/proc/meminfo"
	for i in 0 1 2 3; do
		printf 'processor\t: %s\nvendor_id\t: AuthenticAMD\nmodel name\t: AMD Ryzen 5 7600\n\n' "$i"
	done >"$R/proc/cpuinfo"
	if [ "$laptop" = 1 ]; then
		mkdir -p "$R/sys/class/power_supply/BAT0"
		echo Battery >"$R/sys/class/power_supply/BAT0/type"
	fi
	# souris sans fil : batterie « Device », ne fait pas du PC un portable
	mkdir -p "$R/sys/class/power_supply/hidpp_battery_0"
	echo Battery >"$R/sys/class/power_supply/hidpp_battery_0/type"
	echo Device >"$R/sys/class/power_supply/hidpp_battery_0/scope"
	local D=$R/sys/bus/pci/devices/0000:03:00.0
	echo 0x030000 >"$D/class"
	echo "$gpu" >"$D/vendor"
	echo 8589934592 >"$D/mem_info_vram_total"
	echo "$dmi" >"$R/sys/class/dmi/id/sys_vendor"
}

echo "▸ autotune : portable Radeon, 8 Go"
A=$T/portable
fake "$A" 8000 1 0x1002
NEBULA_ROOT=$A DRY_RUN=1 "$BIN" autotune
J=$A/var/lib/nebula/autotune.json
[ "$(json "$J" laptop)" = true ] || fail "portable non détecté"
[ "$(json "$J" ram_mb)" = 8000 ] || fail "mémoire : $(json "$J" ram_mb)"
[ "$(json "$J" threads)" = 4 ] || fail "threads : $(json "$J" threads)"
[ "$(json "$J" light_effects)" = false ] || fail "effets allégés alors qu'il y a une Radeon"
grep -q '^gpu_device=1$' "$A/etc/gamemode.ini" || fail "GameMode ne vise pas la carte 1"
grep -q 'min(ram / 2, 8192)' "$A/etc/systemd/zram-generator.conf" || fail "zram : moitié de la RAM attendue"
grep -q 'vm.swappiness = 150' "$A/etc/sysctl.d/85-nebula-autotune.conf" || fail "swappiness 150 attendu"
[ ! -e "$A/etc/NetworkManager/conf.d/90-nebula-wifi.conf" ] || fail "portable : Wi-Fi sans veille écrit"
FP=$(cat "$A/var/lib/nebula/autotune.hw")
[[ $FP =~ ^[0-9a-f]{16}$ ]] || fail "empreinte invalide : $FP"
# même empreinte que l'ancien script bash (md5 de « modèle|RAM|portable|virtuel|GPU »)
EXPECT=$(printf '%s' "AMD Ryzen 5 7600|8000|1|none|amd:aucun:card1" | md5sum | cut -c1-16)
[ "$FP" = "$EXPECT" ] || fail "empreinte $FP différente de l'ancienne ($EXPECT)"
# 2e passage : rien ne change, GameMode modifié à la main respecté
echo "; réglé à la main" >"$A/etc/gamemode.ini"
NEBULA_ROOT=$A DRY_RUN=1 "$BIN" autotune >/dev/null
[ "$(cat "$A/etc/gamemode.ini")" = "; réglé à la main" ] || fail "GameMode personnalisé écrasé"

echo "▸ autotune : PC fixe NVIDIA sans pilote, 32 Go"
B=$T/fixe
fake "$B" 32768 0 0x10de
NEBULA_ROOT=$B DRY_RUN=1 "$BIN" autotune >/dev/null
J=$B/var/lib/nebula/autotune.json
[ "$(json "$J" laptop)" = false ] || fail "batterie de souris prise pour un portable"
[ "$(json "$J" nvidia_driver_missing)" = true ] || fail "pilote NVIDIA manquant non signalé"
grep -q 'wifi.powersave = 2' "$B/etc/NetworkManager/conf.d/90-nebula-wifi.conf" || fail "PC fixe : Wi-Fi sans veille absent"
grep -q 'apply_gpu_optimisations=0' "$B/etc/gamemode.ini" || fail "GameMode GPU actif sans Radeon"
grep -q 'vm.swappiness = 100' "$B/etc/sysctl.d/85-nebula-autotune.conf" || fail "swappiness 100 attendu"
json "$J" notes | grep -q NVIDIA || fail "conseil NVIDIA absent"

echo "▸ autotune : machine virtuelle"
C=$T/vm
fake "$C" 4096 0 0x15ad "innotek GmbH"
NEBULA_ROOT=$C DRY_RUN=1 "$BIN" autotune >/dev/null
J=$C/var/lib/nebula/autotune.json
[ "$(json "$J" virtual)" = '"oracle"' ] || fail "VirtualBox non détecté : $(json "$J" virtual)"
[ "$(json "$J" light_effects)" = true ] || fail "effets non allégés en machine virtuelle"
grep -q 'zram-size = ram$' "$C/etc/systemd/zram-generator.conf" || fail "petite RAM : zram = RAM attendu"

echo "▸ autotune-session (journal dans le dossier d'état)"
mkdir -p "$T/home"
HOME=$T/home XDG_STATE_HOME= NEBULA_ROOT=$A NEBULA_SLEEP=0 PATH=/usr/bin:/bin "$BIN" autotune-session
grep -q "Accélération graphique disponible" "$T/home/.local/state/nebula/autotune-session.txt" ||
	fail "journal de session absent"

echo "▸ appel par lien symbolique et commandes refusées"
ln -s "$BIN" "$T/autotune"
OUT=$(NEBULA_ROOT=$A DRY_RUN=1 "$T/autotune")
grep -q "matériel :" <<<"$OUT" || fail "appel par lien autotune"
if "$BIN" inconnue 2>/dev/null; then fail "commande inconnue acceptée"; fi
if "$BIN" snapshots n-importe-quoi 2>/dev/null; then fail "sous-commande inconnue acceptée"; fi
if NEBULA_SNAP_CONFIG="../../etc/passwd" "$BIN" snapshots status 2>/dev/null; then fail "configuration piégée acceptée"; fi
"$BIN" snapshots status
echo "✓ nebula-system OK"

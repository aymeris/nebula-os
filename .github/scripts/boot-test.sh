#!/bin/bash
# Test de démarrage : lance l'ISO dans QEMU (UEFI, comme un vrai PC récent)
# et prend des captures d'écran à intervalles réguliers.
#   boot-test.sh chemin/vers/nebula-os.iso dossier-captures
set -euo pipefail
ISO=$1
OUT=$2
mkdir -p "$OUT"

CODE=/usr/share/OVMF/OVMF_CODE_4M.fd
VARS=/usr/share/OVMF/OVMF_VARS_4M.fd
[ -f "$CODE" ] || { CODE=/usr/share/OVMF/OVMF_CODE.fd; VARS=/usr/share/OVMF/OVMF_VARS.fd; }
cp "$VARS" /tmp/ovmf-vars.fd

ACCEL="-enable-kvm -cpu host"
[ -w /dev/kvm ] || { echo "::warning::KVM indisponible, émulation lente"; ACCEL="-cpu max"; }

# shellcheck disable=SC2086
qemu-system-x86_64 $ACCEL -machine q35 -m 6144 -smp 4 \
	-drive if=pflash,format=raw,readonly=on,file="$CODE" \
	-drive if=pflash,format=raw,file=/tmp/ovmf-vars.fd \
	-cdrom "$ISO" -boot d \
	-vga virtio -display none \
	-netdev user,id=n0 -device virtio-net-pci,netdev=n0 \
	-monitor unix:/tmp/qmon,server,nowait \
	-serial file:"$OUT/serial.log" &
QEMU=$!

mon() { echo "$1" | socat - UNIX-CONNECT:/tmp/qmon >/dev/null 2>&1 || true; }
shot() {
	mon "screendump /tmp/shot.ppm"
	sleep 1
	if [ -s /tmp/shot.ppm ]; then
		convert /tmp/shot.ppm "$OUT/$1.png" && echo "capture : $1"
	fi
}

START=$(date +%s)
at() {  # attend jusqu'à N secondes après le démarrage
	while [ $(( $(date +%s) - START )) -lt "$1" ]; do sleep 1; done
}

at 8;   shot 01-menu-demarrage
at 12;  mon "sendkey ret"           # valide l'entrée par défaut du menu
at 30;  shot 02-plymouth
at 60;  shot 03-chargement
at 100; shot 04-session
at 150; shot 05-bureau
at 210; shot 06-bureau-final

kill "$QEMU" 2>/dev/null || true
wait "$QEMU" 2>/dev/null || true
ls -l "$OUT"

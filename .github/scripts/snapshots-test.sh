#!/bin/bash
# Test des instantanés Nébula OS sur un vrai volume Btrfs (image disque montée en boucle) :
# préparation de snapper, point de restauration, puis « mise à jour » simulée (instantanés
# avant / après, comme le crochet apt) et annulation : le fichier doit revenir à l'état d'avant,
# et le dossier hors instantanés (comme /home) ne doit pas bouger.
set -euo pipefail
SCRIPT=$PWD/livebuild/config/includes.chroot_after_packages/usr/lib/nebula/snapshots
sed -i 's/\r$//' "$SCRIPT"
sudo apt-get update -qq
sudo apt-get install -y -qq --no-install-recommends btrfs-progs snapper >/dev/null
snapper --version | head -1

IMG=$(mktemp)
MNT=/mnt/nebula-test
truncate -s 1G "$IMG"
mkfs.btrfs -q "$IMG"
sudo mkdir -p "$MNT"
sudo mount -o loop "$IMG" "$MNT"
sudo btrfs subvolume create "$MNT/home" >/dev/null  # sous-volume à part : jamais restauré
export NEBULA_SNAP_ROOT=$MNT NEBULA_SNAP_CONFIG=nebulatest
run() { sudo --preserve-env=NEBULA_SNAP_ROOT,NEBULA_SNAP_CONFIG sh "$SCRIPT" "$@"; }
fail() { echo "✗ $*"; exit 1; }

echo "▸ setup"
run setup
[ -f /etc/snapper/configs/nebulatest ] || fail "configuration snapper absente"
run setup  # deuxième passage : ne doit rien casser
run status

echo "▸ create"
run create "Test"

echo "▸ mise à jour simulée (pre → changements → post)"
echo "version 1" | sudo tee "$MNT/programme" >/dev/null
echo "document" | sudo tee "$MNT/home/doc.txt" >/dev/null
PRE=$(sudo snapper --no-dbus -c nebulatest create -t pre -p -c number -d "apt")
echo "version 2" | sudo tee "$MNT/programme" >/dev/null
echo "nouveau" | sudo tee "$MNT/ajoute-par-la-maj" >/dev/null
echo "document modifié" | sudo tee "$MNT/home/doc.txt" >/dev/null
sudo snapper --no-dbus -c nebulatest create -t post --pre-number "$PRE" -c number -d "apt"

echo "▸ undo"
run undo
[ "$(cat "$MNT/programme")" = "version 1" ] || fail "le fichier n'est pas revenu à la version d'avant"
[ ! -e "$MNT/ajoute-par-la-maj" ] || fail "le fichier ajouté par la mise à jour est toujours là"
[ "$(cat "$MNT/home/doc.txt")" = "document modifié" ] || fail "le dossier personnel a été modifié"
run status | grep -q "Avant l'annulation" || fail "instantané de sécurité absent"

echo "▸ système sans Btrfs : message clair, pas d'erreur"
NEBULA_SNAP_ROOT=/ sudo --preserve-env=NEBULA_SNAP_CONFIG NEBULA_SNAP_ROOT=/ sh "$SCRIPT" status
if NEBULA_SNAP_ROOT=/ sudo NEBULA_SNAP_ROOT=/ sh "$SCRIPT" undo; then fail "undo devrait refuser hors Btrfs"; fi

sudo umount "$MNT"
rm -f "$IMG"
echo "✓ Instantanés : préparation, point de restauration et annulation d'une mise à jour OK"

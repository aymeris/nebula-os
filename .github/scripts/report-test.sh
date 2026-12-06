#!/bin/bash
# Test de « Signaler un problème » : le rapport est créé dans le dossier de l'utilisateur,
# lui appartient, et ne contient ni le nom de la machine, ni le nom d'utilisateur, ni ses
# adresses IP ou MAC.
set -euo pipefail
SCRIPT=$PWD/livebuild/config/includes.chroot_after_packages/usr/lib/nebula/report
sed -i 's/\r$//' "$SCRIPT"
rm -f "$HOME"/rapport-nebula-*.txt "$HOME"/Desktop/rapport-nebula-*.txt
sudo PKEXEC_UID="$(id -u)" bash "$SCRIPT"
R=$(ls -1 "$HOME"/rapport-nebula-*.txt "$HOME"/Desktop/rapport-nebula-*.txt 2>/dev/null | head -1)
[ -n "$R" ] || { echo "✗ rapport absent"; exit 1; }
[ "$(stat -c %u "$R")" = "$(id -u)" ] || { echo "✗ le rapport n'appartient pas à l'utilisateur"; exit 1; }
echo "Rapport : $R ($(wc -l <"$R") lignes)"
leak=0
check() { # check <description> <texte interdit>
	[ -n "$2" ] || return 0
	if grep -qwF -- "$2" "$R"; then echo "✗ fuite : $1 ($2)"; grep -nwF -- "$2" "$R" | head -3; leak=1; fi
}
check "nom de la machine" "$(hostname)"
check "nom d'utilisateur" "$(id -un)"
check "dossier personnel" "$HOME"
for ip in $(hostname -I); do check "adresse IP" "$ip"; done
for mac in $(cat /sys/class/net/*/address 2>/dev/null | grep -v '^00:00:00:00:00:00$'); do check "adresse MAC" "$mac"; done
grep -q "<utilisateur>" "$R" || echo "(aucun nom d'utilisateur à masquer dans ce rapport)"
grep -q "════════ Matériel" "$R" || { echo "✗ section Matériel absente"; exit 1; }
[ "$leak" = 0 ] || exit 1
echo "✓ Rapport anonyme : aucune donnée personnelle trouvée"

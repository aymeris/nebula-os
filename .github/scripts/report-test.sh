#!/bin/bash
# Test de « Signaler un problème » : le rapport est créé dans le dossier de l'utilisateur,
# lui appartient, et ne contient ni le nom de la machine, ni le nom d'utilisateur, ni ses
# adresses IP ou MAC.
set -euo pipefail
# nebula-system (C++) compilé avant : cmake --build store/build --target nebula-system
BIN=${1:-$PWD/store/build/nebula-system}
[ -x "$BIN" ] || { echo "✗ $BIN introuvable"; exit 1; }
rm -f "$HOME"/rapport-nebula-*.txt "$HOME"/Desktop/rapport-nebula-*.txt
sudo PKEXEC_UID="$(id -u)" "$BIN" report
R=$(find "$HOME" -maxdepth 2 -name 'rapport-nebula-*.txt' -type f 2>/dev/null | head -1 || true)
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

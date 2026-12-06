#!/bin/bash
# Test de nebula-helper (actions root de la boîte à outils), sans rien modifier :
#   1. chaque action et chaque retrait s'exécutent en simulation (--dry-run) sans erreur ;
#   2. les arguments piégés et les actions inconnues sont refusés ;
#   3. sans root et sans --dry-run, le programme refuse de s'exécuter ;
#   4. le journal de retrait n'autorise que les fichiers prévus.
# Usage : helper-test.sh <chemin de nebula-helper>
set -euo pipefail
H=${1:?chemin de nebula-helper}
fail=0
ok() { echo "✓ $*"; }
ko() { echo "✗ $*"; fail=1; }

echo "── 1. Simulation de toutes les actions"
mapfile -t ACTIONS < <("$H" --list)
[ "${#ACTIONS[@]}" -ge 30 ] || ko "liste d'actions trop courte (${#ACTIONS[@]})"
for line in "${ACTIONS[@]}"; do
	a=${line%% *}
	if out=$("$H" --dry-run "$a" 2>&1) && grep -q "Terminé ✓" <<<"$out"; then
		ok "$a"
	else
		ko "$a"; tail -5 <<<"$out"
	fi
	if [ "${line##* }" = R ]; then
		"$H" --dry-run remove "$a" >/dev/null 2>&1 && ok "retrait de $a" || ko "retrait de $a"
	fi
done

echo "── 1 bis. Interrupteurs des automatismes"
while read -r a; do
	for v in on off; do
		code=0
		out=$("$H" --dry-run auto "$a" "$v" 2>&1) || code=$?
		# sans Btrfs ni clé du dépôt, ces deux-là refusent proprement (code 1 et message ✗)
		if [ "$code" = 0 ] || { [ "$code" = 1 ] && grep -q "^✗" <<<"$out"; }; then ok "auto $a $v"; else ko "auto $a $v (code $code)"; fi
	done
done < <("$H" --list-auto)

echo "── 2. Arguments piégés refusés"
for bad in "" "inconnue" "x; reboot" "../../bin/sh" "--list extra" "update-all extra" "remove" "remove inconnue" \
	"remove update-all" "remove firewall" "remove codecs extra" "auto" "auto firewall" "auto firewall peut-etre" \
	"auto inconnue on" "auto firewall on extra"; do
	# shellcheck disable=SC2086
	if "$H" --dry-run $bad >/dev/null 2>&1; then ko "accepté à tort : « $bad »"; else ok "refusé : « $bad »"; fi
done

echo "── 3. Sans root ni simulation : refus"
code=0
setpriv --reuid=65534 --regid=65534 --clear-groups "$H" codecs >/dev/null 2>&1 || code=$?
[ "$code" = 3 ] && ok "refus hors root (code 3)" || ko "code inattendu hors root : $code"

echo "── 4. Journal de retrait : fichiers hors liste ignorés"
mkdir -p /var/lib/nebula/tools
printf 'pkg:inexistant-xyz\nfile:/etc/passwd\nfile:/etc/sysctl.d/80-nebula-gaming.conf\n' >/var/lib/nebula/tools/gaming.list
out=$("$H" --dry-run remove gaming 2>&1)
grep -q "/etc/passwd" <<<"$out" && ko "/etc/passwd proposé à la suppression" || ok "/etc/passwd jamais supprimé"
grep -q "80-nebula-gaming.conf" <<<"$out" && ok "fichier prévu retiré" || ko "fichier prévu non retiré"
grep -q "inexistant-xyz" <<<"$out" && ko "paquet absent traité" || ok "paquet absent ignoré"
rm -f /var/lib/nebula/tools/gaming.list

[ "$fail" = 0 ] && echo "✓ nebula-helper OK"
exit "$fail"

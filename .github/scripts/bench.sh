#!/bin/bash
# Mesures de performance de Nébula Store (mode démo, sans écran) comparées au budget
# store/tests/perf-budget.txt :
#   - mémoire résidente et taille des binaires : échec au-delà de +10 % ;
#   - temps jusqu'à la première image : machines CI partagées, donc bruitées → médiane de
#     5 lancements ; avertissement au-delà de +10 %, échec au-delà de +50 %.
# Usage : bench.sh <dossier de build>
set -euo pipefail
BUILD=${1:?dossier de build}
BUDGET=store/tests/perf-budget.txt
export QT_QPA_PLATFORM=offscreen NEBULA_DEMO=1 HOME=${HOME:-/root}

median() { sort -n | awk '{a[NR]=$1} END {print (NR%2 ? a[(NR+1)/2] : (a[NR/2]+a[NR/2+1])/2)}'; }

T=(); M=()
for i in 1 2 3 4 5; do
	rm -f /tmp/profile.txt
	NEBULA_PROFILE=/tmp/profile.txt timeout 60 "$BUILD/nebula-store" --bench /tmp/bench.txt
	T+=("$(awk '/^first_frame_ms/{print $2}' /tmp/bench.txt)")
	M+=("$(awk '/^rss_kib/{print $2}' /tmp/bench.txt)")
done
first=$(printf '%s\n' "${T[@]}" | median)
rss=$(printf '%s\n' "${M[@]}" | median)
size_store=$(stat -c %s "$BUILD/nebula-store")
size_helper=$(stat -c %s "$BUILD/nebula-perfmode-helper")
size_tools=$(stat -c %s "$BUILD/nebula-helper")
size_system=$(stat -c %s "$BUILD/nebula-system")
size_cli=$(stat -c %s "$BUILD/nebula-cli")

# étapes du démarrage (dernier lancement) : dans le journal et en annotation (lisible sans le journal)
cat /tmp/profile.txt
echo "::notice title=Profil de démarrage::$(sed 's/%/%25/g' /tmp/profile.txt | awk '{printf "%s%%0A", $0}')"
printf '%-28s %12s %12s\n' "Mesure" "Valeur" "Budget"
fail=0
check() { # check <nom> <valeur> <tolérance avertissement %> <tolérance échec %>
	local name=$1 val=$2 warn=$3 hard=$4 ref
	ref=$(awk -v k="$name" '$1==k{print $2}' "$BUDGET" 2>/dev/null || true)
	printf '%-28s %12s %12s\n' "$name" "$val" "${ref:--}"
	[ -n "$ref" ] || return 0
	if awk -v v="$val" -v r="$ref" -v t="$hard" 'BEGIN{exit !(v > r*(1+t/100))}'; then
		echo "::error::$name = $val (budget $ref, +$hard % max)"
		fail=1
	elif awk -v v="$val" -v r="$ref" -v t="$warn" 'BEGIN{exit !(v > r*(1+t/100))}'; then
		echo "::warning::$name = $val (budget $ref, plus de +$warn %)"
	fi
}
check first_frame_ms "$first" 10 50
check rss_kib "$rss" 10 10
check size_store_bytes "$size_store" 10 10
check size_helper_bytes "$size_helper" 10 10
check size_nebula_helper_bytes "$size_tools" 10 10
check size_nebula_system_bytes "$size_system" 10 10
check size_nebula_cli_bytes "$size_cli" 10 10

[ -f "$BUDGET" ] || echo "(pas encore de budget : copier les valeurs ci-dessus dans $BUDGET)"
exit "$fail"

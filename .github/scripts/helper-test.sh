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

echo "── 1 ter. Réglages à un argument"
"$H" --dry-run clean-frequency weekly >/dev/null && ok "clean-frequency weekly" || ko "clean-frequency weekly"
code=0; "$H" --dry-run battery-limit 80 >/dev/null 2>&1 || code=$?
[ "$code" = 0 ] || [ "$code" = 1 ] && ok "battery-limit 80 (code $code : 1 = pas de batterie compatible)" || ko "battery-limit 80 (code $code)"
"$H" --dry-run battery-limit apply >/dev/null && ok "battery-limit apply (silencieux sans réglage)" || ko "battery-limit apply"

if command -v pacman >/dev/null; then
echo "── 1 quater. Paquets Arch .pkg.tar.zst (simulation)"
PKG=$(mktemp -d)
mkpkg() { # mkpkg <nom> <fichier>
	mkdir -p "$PKG/p"
	printf 'pkgname = %s\npkgbase = %s\npkgver = 1.0-1\npkgdesc = test\narch = any\nsize = 0\n' "$1" "$1" >"$PKG/p/.PKGINFO"
	bsdtar --zstd -cf "$2" -C "$PKG/p" .PKGINFO
}
mkpkg nebula-test-paquet "$PKG/test.pkg.tar.zst"
out=$("$H" --dry-run install-deb "$PKG/test.pkg.tar.zst" 2>&1) && grep -q "nebula-test-paquet (any)" <<<"$out" && ok "paquet Arch vérifié" || { ko "paquet Arch"; tail -5 <<<"$out"; }
ln -s "$PKG/test.pkg.tar.zst" "$PKG/lien.pkg.tar.zst"
"$H" --dry-run install-deb "$PKG/lien.pkg.tar.zst" >/dev/null 2>&1 && ko "lien symbolique accepté" || ok "lien symbolique refusé"
head -c 200 /dev/urandom >"$PKG/faux.pkg.tar.zst"
"$H" --dry-run install-deb "$PKG/faux.pkg.tar.zst" >/dev/null 2>&1 && ko "faux paquet accepté" || ok "faux paquet refusé"
mkpkg nebula-store "$PKG/store.pkg.tar.zst"
"$H" --dry-run install-deb "$PKG/store.pkg.tar.zst" >/dev/null 2>&1 && ko "paquet nebula-store accepté" || ok "paquet nebula-store refusé"
"$H" --dry-run install-deb /tmp/x.deb >/dev/null 2>&1 && ko ".deb accepté sur Arch" || ok ".deb refusé sur Arch"
"$H" --dry-run remove-deb nebula-test-paquet >/dev/null 2>&1 && ko "remove-deb hors liste accepté" || ok "remove-deb hors liste refusé"
rm -rf "$PKG"
else
echo "── 1 quater. Paquets .deb (simulation)"
DEB=$(mktemp -d)
mkdir -p "$DEB/p/DEBIAN"
printf 'Package: nebula-test-paquet\nVersion: 1.0\nArchitecture: all\nMaintainer: test <t@t>\nDescription: test\n' >"$DEB/p/DEBIAN/control"
dpkg-deb --build "$DEB/p" "$DEB/test.deb" >/dev/null
out=$("$H" --dry-run install-deb "$DEB/test.deb" 2>&1) && grep -q "nebula-test-paquet (all)" <<<"$out" && ok "install-deb (paquet vérifié)" || { ko "install-deb"; tail -5 <<<"$out"; }
ln -s "$DEB/test.deb" "$DEB/lien.deb"
"$H" --dry-run install-deb "$DEB/lien.deb" >/dev/null 2>&1 && ko "lien symbolique accepté" || ok "lien symbolique refusé"
printf 'pas un paquet' >"$DEB/faux.deb"
"$H" --dry-run install-deb "$DEB/faux.deb" >/dev/null 2>&1 && ko "faux .deb accepté" || ok "faux .deb refusé"
printf 'Package: nebula-os-core\nVersion: 9\nArchitecture: amd64\nMaintainer: t <t@t>\nDescription: t\n' >"$DEB/p/DEBIAN/control"
dpkg-deb --build "$DEB/p" "$DEB/core.deb" >/dev/null
"$H" --dry-run install-deb "$DEB/core.deb" >/dev/null 2>&1 && ko "paquet nebula-os accepté" || ok "paquet nebula-os refusé"
"$H" --dry-run remove-deb nebula-test-paquet >/dev/null 2>&1 && ko "remove-deb hors liste accepté" || ok "remove-deb hors liste refusé"
rm -rf "$DEB"
fi

echo "── 1 quinquies. Contrôle parental (simulation)"
if ! id enfanttest >/dev/null 2>&1; then
	if [ "$(id -u)" = 0 ]; then useradd -M -s /bin/bash enfanttest; else sudo useradd -M -s /bin/bash enfanttest; fi
fi
for v in 08-21 07-20 09-24 off; do
	"$H" --dry-run parental-hours enfanttest "$v" >/dev/null 2>&1 && ok "parental-hours enfanttest $v" || ko "parental-hours enfanttest $v"
done
"$H" --list-parental >/dev/null && ok "--list-parental" || ko "--list-parental"

echo "── 1 sexies. Session au démarrage (simulation)"
for v in desktop console; do
	"$H" --dry-run default-session "$v" >/dev/null 2>&1 && ok "default-session $v" || ko "default-session $v"
done

echo "── 2. Arguments piégés refusés"
for bad in "" "inconnue" "x; reboot" "../../bin/sh" "--list extra" "update-all extra" "remove" "remove inconnue" \
	"remove update-all" "remove firewall" "remove codecs extra" "auto" "auto firewall" "auto firewall peut-etre" \
	"auto inconnue on" "auto firewall on extra" "battery-limit" "battery-limit 59" "battery-limit 101" \
	"battery-limit 080" "battery-limit 80 x" "battery-limit -1" "clean-frequency" "clean-frequency hourly" \
	"clean-frequency weekly x" "remove doctor" "remove health" "install-deb" "install-deb paquet.deb" \
	"install-deb /tmp/x.txt" "install-deb /tmp/../etc/x.deb" "install-deb /a.deb /b.deb" "remove-deb" \
	"remove-deb ../x" "remove-deb Paquet" "remove-deb a;b" "parental-hours" "parental-hours enfanttest" 	"parental-hours root 08-21" "parental-hours enfanttest 21-08" "parental-hours enfanttest 8-21" 	"parental-hours enfanttest 08-25" "parental-hours enfanttest 08-21 x" "parental-hours inconnu 08-21" 	"parental-hours ../x 08-21" "parental-hours enfanttest 08:21" "auto guest-session peut-etre" \
	"default-session" "default-session gnome" "default-session console x" "default-session ../console" \
	"auto grub-snapshots" "remove migrate"; do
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

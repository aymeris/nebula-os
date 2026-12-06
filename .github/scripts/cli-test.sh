#!/bin/bash
# Test des commandes du terminal (nebula-cli, C++) : chaque commande appelée par son lien,
# comme dans /usr/bin, avec ses vrais outils (chafa, qrencode, figlet) et des entrées piégées.
# Usage : cli-test.sh <chemin de nebula-cli>
set -euo pipefail
BIN=$(readlink -f "${1:?chemin de nebula-cli}")
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
fail() { echo "✗ $*"; exit 1; }
# code de sortie attendu : expect <code> <commande…>
expect() {
	local want=$1 got=0
	shift
	"$@" >"$T/out" 2>"$T/err" || got=$?
	[ "$got" = "$want" ] || { cat "$T/out" "$T/err"; fail "« $* » : code $got au lieu de $want"; }
}
export DEBIAN_FRONTEND=noninteractive
apt-get install -y -qq --no-install-recommends chafa qrencode figlet >/dev/null

mkdir -p "$T/bin"
for c in img gif vid qrc fond palette titre terminal-aide osint nebula-live-setup; do ln -s "$BIN" "$T/bin/$c"; done
export PATH=$T/bin:$PATH COLUMNS=100 LINES=40

echo "▸ appel direct et commandes inconnues"
expect 0 "$BIN" palette '#000000'
expect 2 "$BIN"
expect 2 "$BIN" inconnue

echo "▸ palette"
expect 0 palette '#8b5cf6'
grep -q "rgb(139, 92, 246)" "$T/out" || fail "palette : mauvaise conversion"
grep -q "#8b5cf6" "$T/out" || fail "palette : code hexadécimal absent"
expect 1 palette zz
expect 0 palette
grep -q "Dégradé 24 bits" "$T/out" || fail "palette complète"

echo "▸ titre"
expect 0 titre -c '#ff0000' '#0000ff' Salut
grep -q $'\e\\[1;38;2;255;0;0m' "$T/out" || fail "titre : dégradé absent"
[ "$(wc -l <"$T/out")" -ge 4 ] || fail "titre : figlet non utilisé"
expect 2 titre -c '#zzzzzz' '#000000' x
expect 2 titre -p '../../etc/passwd' x
expect 0 titre -p small Nebula
PATH=$T/vide expect 0 "$T/bin/titre" Bonjour  # sans figlet : texte simple en couleurs
grep -q "Bonjour" "$T/out" && fail "titre sans figlet : chaque lettre doit être colorée"
grep -q "B" "$T/out" || fail "titre sans figlet : texte absent"

echo "▸ qrc"
expect 0 qrc "Bonjour"
[ -s "$T/out" ] || fail "qrc : rien affiché"
expect 0 qrc -o "$T/code" "https://exemple.fr"
[ "$(head -c 4 "$T/code.png" | od -An -tx1 | tr -d ' \n')" = 89504e47 ] || fail "qrc -o : PNG invalide"
echo "depuis un tube" | qrc >"$T/out" || fail "qrc depuis stdin"
expect 0 qrc --wifi "Ma;Box" 'p@ss:"x'
expect 1 qrc "$(head -c 3000 /dev/zero | tr '\0' a)"
expect 2 qrc -o

echo "▸ img / gif"
expect 0 img
grep -q "^img — " "$T/out" || fail "img : aide"
expect 0 gif -h
grep -q "^gif — " "$T/out" || fail "gif : aide"
expect 2 img -l 0 x
expect 2 img -l 12345 x
expect 2 img -z x
expect 0 img -l 30 "$T/code.png"
[ -s "$T/out" ] || fail "img : rien affiché"
expect 0 img -t "$T/code.png"
cp "$T/code.png" "$T/b.PNG"
echo "pas une image" >"$T/texte.txt"
expect 0 img "$T"
grep -q "code.png" "$T/out" && grep -q "b.PNG" "$T/out" || fail "img : galerie du dossier"
grep -q "texte.txt" "$T/out" && fail "img : un fichier texte affiché dans la galerie"
expect 1 img "$T/absent.png"
cp "$T/texte.txt" "$T/faux.png"
expect 1 img "$T/faux.png"

echo "▸ vid, fond, osint, terminal-aide, nebula-live-setup"
expect 1 vid film.mp4  # timg absent : message clair
grep -q "timg est absent" "$T/err" || fail "vid : message timg"
expect 0 fond
expect 0 fond --liste
expect 1 fond "$T/texte.txt"
grep -q "ce n'est pas une image" "$T/err" || fail "fond : signature non vérifiée"
expect 1 fond NomInexistant
expect 1 fond '../../etc'
expect 0 osint
grep -q "Boîte à outils OSINT" "$T/out" || fail "osint : titre"
expect 0 terminal-aide
grep -q "img" "$T/out" || fail "terminal-aide"
expect 0 nebula-live-setup  # hors session live : ne fait rien
echo "✓ nebula-cli OK"

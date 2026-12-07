#!/bin/bash
# Construit le paquet Debian « nebula-os-core » : Nébula Store, les modes de performance,
# la boîte à outils et les outils du système (tous en C++). Grâce à ce paquet, un PC déjà installé
# reçoit les nouvelles versions de Nébula OS par les mises à jour normales (apt / le store).
#
#   packaging/build-debs.sh [dossier_de_sortie]      (défaut : out/debs)
#
# Prérequis : Nébula Store compilé dans store/build (voir build.sh) et dpkg-dev.
# Version : NEBULA_VERSION (la CI met 1.0.<numéro du build>), sinon 1.0.0~localAAAAMMJJHHMM,
# toujours plus ancienne qu'une version de la CI.
set -euo pipefail
ROOT=$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)
OUT=${1:-$ROOT/out/debs}
INC=$ROOT/livebuild/config/includes.chroot_after_packages
BUILD=$ROOT/store/build
VERSION=${NEBULA_VERSION:-1.0.0~local$(date -u +%Y%m%d%H%M)}
PKG=nebula-os-core

for f in nebula-store nebula-perf nebula-perfmode-helper nebula-helper nebula-system nebula-cli; do
	[ -x "$BUILD/$f" ] || { echo "✗ $BUILD/$f introuvable : compilez d'abord Nébula Store" >&2; exit 1; }
done
command -v dpkg-shlibdeps >/dev/null || { echo "✗ dpkg-dev manquant (apt install dpkg-dev)" >&2; exit 1; }

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
D=$WORK/$PKG
mkdir -p "$D/DEBIAN" "$OUT"

# ── programmes compilés ────────────────────────────────────────────
install -Dm755 "$BUILD/nebula-store" "$D/usr/bin/nebula-store"
install -Dm755 "$BUILD/nebula-perf" "$D/usr/bin/nebula-perf"
install -Dm755 "$BUILD/nebula-perfmode-helper" "$D/usr/libexec/nebula-perfmode-helper"
install -Dm755 "$BUILD/nebula-helper" "$D/usr/libexec/nebula-helper"
# outils du système : un seul programme, une commande par lien (snapshots, report, autotune…)
install -Dm755 "$BUILD/nebula-system" "$D/usr/lib/nebula/nebula-system"
for c in snapshots system-setup report autotune autotune-session firstboot flatpak-firstboot install-osint; do
	ln -s nebula-system "$D/usr/lib/nebula/$c"
done
# commandes du terminal : un seul programme C++, une commande par lien dans /usr/bin
install -Dm755 "$BUILD/nebula-cli" "$D/usr/lib/nebula/nebula-cli"
for c in img gif vid qrc fond palette titre terminal-aide osint nebula-live-setup; do
	ln -s ../lib/nebula/nebula-cli "$D/usr/bin/$c"
done
# messages en anglais des outils ci-dessus (lus par clitr.h ; vérifiés en CI par nebula-i18n --cli --check)
install -Dm644 "$ROOT/store/i18n/cli-en.json" "$D/usr/share/nebula/i18n/cli-en.json"
# widgets Nébula : plugin QML en C++ (org.nebula.widgets) ; les widgets QML sont copiés plus bas
QMLSRC=$BUILD/qml/org/nebula/widgets
QMLDST=$D/usr/lib/x86_64-linux-gnu/qt6/qml/org/nebula/widgets
WIDGET_SO=$(find "$QMLSRC" -maxdepth 1 -name 'libnebulawidgets*.so' 2>/dev/null | head -1)
[ -f "$QMLSRC/qmldir" ] && [ -n "$WIDGET_SO" ] || { echo "✗ plugin des widgets introuvable (qt6-declarative-dev manquant ?)" >&2; exit 1; }
install -Dm644 "$QMLSRC/qmldir" "$QMLDST/qmldir"
install -m755 "$WIDGET_SO" "$QMLDST/"
for f in "$QMLSRC"/*.qmltypes; do [ -f "$f" ] && install -m644 "$f" "$QMLDST/"; done
strip --strip-unneeded "$QMLDST"/*.so 2>/dev/null || true
strip --strip-unneeded "$D/usr/bin/nebula-store" "$D/usr/bin/nebula-perf" "$D/usr/libexec/nebula-perfmode-helper" \
	"$D/usr/libexec/nebula-helper" "$D/usr/lib/nebula/nebula-system" "$D/usr/lib/nebula/nebula-cli" 2>/dev/null || true

# ── commandes, réglages et données de Nébula OS (mêmes fichiers que dans l'ISO) ──
copy() { # copy <chemin relatif> <mode>
	install -Dm"$2" "$INC/$1" "$D/$1"
	sed -i 's/\r$//' "$D/$1" 2>/dev/null || true
}
for f in "$INC"/usr/share/nebula/*; do
	[ -f "$f" ] && copy "usr/share/nebula/$(basename "$f")" 644
done
for f in "$INC"/usr/share/polkit-1/actions/org.nebula.*.policy "$INC"/usr/share/applications/nebula-*.desktop \
	"$INC"/usr/lib/systemd/system/nebula-* "$INC"/usr/share/pam-configs/nebula-*; do
	[ -f "$f" ] && copy "${f#"$INC"/}" 644
done
if [ -d "$INC/usr/share/nebula/aide" ]; then  # centre d'aide hors ligne
	mkdir -p "$D/usr/share/nebula"
	cp -r "$INC/usr/share/nebula/aide" "$D/usr/share/nebula/"
	chmod -R u=rwX,go=rX "$D/usr/share/nebula/aide"
fi
for w in "$INC"/usr/share/plasma/plasmoids/org.nebula.*; do
	[ -d "$w" ] || continue
	mkdir -p "$D/usr/share/plasma/plasmoids"
	cp -r "$w" "$D/usr/share/plasma/plasmoids/"
done
printf 'version=%s\n' "$VERSION" >"$D/usr/share/nebula/package-version"
# clé publique du dépôt Nébula : apt vérifie avec elle chaque mise à jour
if [ -f "$ROOT/packaging/nebula-archive-keyring.gpg" ]; then
	install -Dm644 "$ROOT/packaging/nebula-archive-keyring.gpg" "$D/usr/share/keyrings/nebula-archive-keyring.gpg"
fi

# ── dépendances calculées depuis les bibliothèques réellement utilisées ──
mkdir -p "$WORK/debian"
printf 'Source: %s\n\nPackage: %s\nArchitecture: amd64\n' "$PKG" "$PKG" >"$WORK/debian/control"
SHLIBS=$(cd "$WORK" && dpkg-shlibdeps -O "$D/usr/bin/nebula-store" "$D/usr/bin/nebula-perf" \
	"$D/usr/libexec/nebula-perfmode-helper" "$D/usr/libexec/nebula-helper" "$D/usr/lib/nebula/nebula-system" "$D/usr/lib/nebula/nebula-cli" \
	"$QMLDST"/*.so 2>/dev/null | sed -n 's/^shlibs:Depends=//p')
[ -n "$SHLIBS" ] || { echo "✗ dpkg-shlibdeps n'a trouvé aucune dépendance" >&2; exit 1; }

SIZE=$(du -sk --exclude=DEBIAN "$D" | cut -f1)
cat >"$D/DEBIAN/control" <<EOF
Package: $PKG
Version: $VERSION
Architecture: amd64
Maintainer: Nebula OS <nebula-os@users.noreply.github.com>
Installed-Size: $SIZE
Depends: $SHLIBS, pkexec | policykit-1, qt6-svg-plugins | libqt6svg6
Recommends: nebula-os-theme, power-profiles-daemon, snapper, plasma-wallpapers-addons, bibata-cursor-theme
Section: admin
Priority: optional
Homepage: https://github.com/aymeris/nebula-os
Description: Nébula OS — store, modes de performance et outils du système
 Nébula Store (applications Flathub, personnalisation, pilotes, boîte à outils),
 les modes de performance (nebula-perf et son outil système) et les outils
 du système de Nébula OS. Mis à jour automatiquement depuis le dépôt Nébula.
EOF

find "$D" -type d -exec chmod 755 {} +
OUTFILE=$OUT/${PKG}_${VERSION}_amd64.deb
dpkg-deb --root-owner-group -Zxz --build "$D" "$OUTFILE" >/dev/null
echo "✓ $(basename "$OUTFILE") ($(du -h "$OUTFILE" | cut -f1))"
dpkg-deb --info "$OUTFILE" | sed -n 's/^ \(Version\|Depends\):/  \1:/p'

# ── 2e paquet : nebula-os-theme (fonds d'écran, couleurs, thèmes de connexion, de démarrage
#    et de GRUB, icônes). Sa version ne change que si ces fichiers changent
#    (NEBULA_THEME_VERSION = date du dernier commit qui les touche) : pas de gros
#    téléchargement à chaque mise à jour.
TVERSION=${NEBULA_THEME_VERSION:-$VERSION}
T=$WORK/nebula-os-theme
mkdir -p "$T/DEBIAN"
for p in usr/share/wallpapers usr/share/color-schemes usr/share/plasma/look-and-feel usr/share/plymouth/themes/nebula \
	usr/share/sddm/themes/nebula usr/share/icons/hicolor usr/share/icons/Nebula \
	usr/share/sounds/nebula boot/grub/themes/nebula; do
	[ -e "$INC/$p" ] || continue
	mkdir -p "$T/$(dirname "$p")"
	cp -a "$INC/$p" "$T/$p"
done
# curseurs et sons Nébula, générés en C++ à la compilation (store/build/generated, nebula-theme-gen)
for p in icons sounds; do
	[ -d "$BUILD/generated/$p" ] || { echo "✗ $BUILD/generated/$p introuvable : compilez d'abord Nébula Store" >&2; exit 1; }
	mkdir -p "$T/usr/share/$p"
	cp -a "$BUILD/generated/$p/." "$T/usr/share/$p/"
done
find "$T" -path "$T/DEBIAN" -prune -o -type f -exec chmod 644 {} + -o -type d -exec chmod 755 {} +
TSIZE=$(du -sk --exclude=DEBIAN "$T" | cut -f1)
cat >"$T/DEBIAN/control" <<CTRL
Package: nebula-os-theme
Version: $TVERSION
Architecture: all
Maintainer: Nebula OS <nebula-os@users.noreply.github.com>
Installed-Size: $TSIZE
Section: x11
Priority: optional
Homepage: https://github.com/aymeris/nebula-os
Description: Nébula OS — fonds d'écran, couleurs et thèmes
 Fonds d'écran, schémas de couleurs (dont le contraste élevé), thème global
 Plasma, écran de connexion, écran de démarrage, thème GRUB et icônes de
 Nébula OS. Mis à jour depuis le dépôt Nébula.
CTRL
TOUT=$OUT/nebula-os-theme_${TVERSION}_all.deb
# Paquet reproductible : même version → mêmes octets d'une publication à l'autre (sinon apt
# signale « Hash Sum mismatch » à qui télécharge pendant une republication du dépôt).
TEPOCH=${TVERSION##*.}
if [[ $TEPOCH =~ ^[0-9]{9,}$ ]]; then
	find "$T" -exec touch -h -d "@$TEPOCH" {} +
	export SOURCE_DATE_EPOCH=$TEPOCH
fi
dpkg-deb --root-owner-group -Zxz --build "$T" "$TOUT" >/dev/null
unset SOURCE_DATE_EPOCH
echo "✓ $(basename "$TOUT") ($(du -h "$TOUT" | cut -f1))"

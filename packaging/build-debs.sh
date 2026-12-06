#!/bin/bash
# Construit le paquet Debian « nebula-os-core » : Nébula Store, les modes de performance,
# la boîte à outils et les scripts du système. Grâce à ce paquet, un PC déjà installé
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

for f in nebula-store nebula-perf nebula-perfmode-helper; do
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
strip --strip-unneeded "$D/usr/bin/nebula-store" "$D/usr/bin/nebula-perf" "$D/usr/libexec/nebula-perfmode-helper" 2>/dev/null || true

# ── scripts et données de Nébula OS (mêmes fichiers que dans l'ISO) ──
copy() { # copy <chemin relatif> <mode>
	install -Dm"$2" "$INC/$1" "$D/$1"
	sed -i 's/\r$//' "$D/$1" 2>/dev/null || true
}
for f in "$INC"/usr/bin/*; do
	case "$(basename "$f")" in nebula-store | nebula-perf) continue ;; esac
	copy "usr/bin/$(basename "$f")" 755
done
copy usr/libexec/nebula-tools 755
for f in "$INC"/usr/lib/nebula/*; do copy "usr/lib/nebula/$(basename "$f")" 755; done
for f in "$INC"/usr/share/nebula/*; do
	[ -f "$f" ] && copy "usr/share/nebula/$(basename "$f")" 644
done
for f in "$INC"/usr/share/polkit-1/actions/org.nebula.*.policy "$INC"/usr/share/applications/nebula-*.desktop; do
	[ -f "$f" ] && copy "${f#"$INC"/}" 644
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
	"$D/usr/libexec/nebula-perfmode-helper" 2>/dev/null | sed -n 's/^shlibs:Depends=//p')
[ -n "$SHLIBS" ] || { echo "✗ dpkg-shlibdeps n'a trouvé aucune dépendance" >&2; exit 1; }

SIZE=$(du -sk --exclude=DEBIAN "$D" | cut -f1)
cat >"$D/DEBIAN/control" <<EOF
Package: $PKG
Version: $VERSION
Architecture: amd64
Maintainer: Nebula OS <nebula-os@users.noreply.github.com>
Installed-Size: $SIZE
Depends: $SHLIBS, pkexec | policykit-1, qt6-svg-plugins | libqt6svg6
Recommends: power-profiles-daemon, snapper
Section: admin
Priority: optional
Homepage: https://github.com/aymeris/nebula-os
Description: Nébula OS — store, modes de performance et outils du système
 Nébula Store (applications Flathub, personnalisation, pilotes, boîte à outils),
 les modes de performance (nebula-perf et son outil système) et les scripts
 de Nébula OS. Mis à jour automatiquement depuis le dépôt Nébula.
EOF

find "$D" -type d -exec chmod 755 {} +
OUTFILE=$OUT/${PKG}_${VERSION}_amd64.deb
dpkg-deb --root-owner-group -Zxz --build "$D" "$OUTFILE" >/dev/null
echo "✓ $(basename "$OUTFILE") ($(du -h "$OUTFILE" | cut -f1))"
dpkg-deb --info "$OUTFILE" | sed -n 's/^ \(Version\|Depends\):/  \1:/p'

#!/bin/bash
# Construit l'ISO de Nébula OS.
#
#   sudo ./build.sh            → sur une machine Debian 13 (ou WSL2 Debian)
#   sudo ./build.sh --docker   → dans un conteneur Debian 13 (il faut Docker)
#   sudo NEBULA_EDITION=lite ./build.sh     → édition Lite (vieux PC) ; « gaming » : édition Gaming
#
# Étapes : compilation de Nébula Store (C++ / Qt 6), puis construction de l'ISO avec live-build.
# L'ISO finale est placée dans le dossier out/.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"
ROOT=$PWD

BUILD_DEPS="live-build apt-utils debootstrap squashfs-tools xorriso isolinux syslinux-common syslinux-utils
	grub-efi-amd64-bin grub-pc-bin mtools dosfstools cpio file ca-certificates dpkg-dev
	build-essential cmake ninja-build qt6-base-dev qt6-svg-dev qt6-declarative-dev curl ca-certificates"

if [ "${1:-}" = "--docker" ]; then
	exec docker run --rm --privileged -e NEBULA_VERSION -e NEBULA_THEME_VERSION -e NEBULA_EDITION \
		-v "$ROOT":/nebula -w /nebula \
		debian:trixie bash -c "
			set -e
			apt-get update
			apt-get install -y --no-install-recommends $(echo $BUILD_DEPS)
			./build.sh"
fi

if [ "$(id -u)" -ne 0 ]; then
	echo "Ce script doit être lancé en root : sudo ./build.sh" >&2
	exit 1
fi
for tool in lb apt-ftparchive cmake ninja g++ dpkg-deb dpkg-shlibdeps; do
	command -v "$tool" >/dev/null || {
		echo "Outil manquant : $tool. Installez les dépendances :" >&2
		echo "  sudo apt install $(echo $BUILD_DEPS)" >&2
		exit 1
	}
done

LB=$ROOT/livebuild
INC=$LB/config/includes.chroot_after_packages
EDITION=${NEBULA_EDITION:-standard}
case "$EDITION" in
standard | lite | gaming) ;;
*)
	echo "Édition inconnue : $EDITION (standard, lite ou gaming)" >&2
	exit 1
	;;
esac

echo "▸ Fins de ligne Unix et droits d'exécution des scripts"
find "$LB/auto" "$LB/config/hooks" -type f -exec sed -i 's/\r$//' {} +
chmod +x "$LB"/auto/* "$LB"/config/hooks/normal/*
chmod 755 "$ROOT"/packaging/*.sh
sed -i 's/\r$//' "$ROOT"/packaging/*.sh

echo "▸ Compilation de Nébula Store et des modes de performance (C++ / Qt 6)"
cmake -S "$ROOT/store" -B "$ROOT/store/build" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$ROOT/store/build"

echo "▸ Paquet Debian nebula-os-core"
# Installé dans l'ISO comme un vrai paquet : il pourra ensuite être mis à jour par apt
# depuis le dépôt Nébula (voir packaging/).
rm -f "$INC/usr/bin/nebula-store" "$INC/usr/bin/nebula-perf" "$INC/usr/libexec/nebula-perfmode-helper" \
	"$INC/usr/libexec/nebula-helper"
rm -rf "$LB/config/packages.chroot"
"$ROOT/packaging/build-debs.sh" "$LB/config/packages.chroot"
# grub-btrfs préinstallé (désactivé tant que l'utilisateur ne l'active pas) ; LACT reste dans le dépôt
"$ROOT/packaging/third-party.sh" "$LB/config/packages.chroot" grub-btrfs

echo "▸ Édition : $EDITION"
# lue par le hook 0600-nebula-edition ; paquets propres à l'édition dans livebuild/editions/
install -Dm644 /dev/null "$INC/etc/nebula/edition"
echo "$EDITION" >"$INC/etc/nebula/edition"
rm -f "$LB/config/package-lists/edition.list.chroot"
if [ -f "$LB/editions/$EDITION.list.chroot" ]; then
	cp "$LB/editions/$EDITION.list.chroot" "$LB/config/package-lists/edition.list.chroot"
fi
LB_EXTRA=()
if [ "$EDITION" != standard ]; then
	LB_EXTRA=(--image-name "nebula-os-$EDITION" --iso-volume "NEBULA_OS_${EDITION^^}")
fi

echo "▸ Construction de l'ISO (cela prend 30 à 90 minutes)"
cd "$LB"
lb clean --binary >/dev/null 2>&1 || true
lb config "${LB_EXTRA[@]}"
lb build

mkdir -p "$ROOT/out"
mv -f "$LB"/*.iso "$ROOT/out/"
ls -lh "$ROOT"/out/*.iso
echo "✓ ISO prête dans out/"

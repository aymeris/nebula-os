#!/bin/bash
# Paquets tiers absents de Debian 13, ajoutés au dépôt APT de Nébula OS (et à l'ISO pour grub-btrfs).
# Chaque source est épinglée : version fixe + somme SHA-256 vérifiée avant usage.
#
#   packaging/third-party.sh <dossier_des_debs> [grub-btrfs] [lact]     (sans nom : tous)
#
#   grub-btrfs (GPL-3.0) : reconstruit ici depuis l'archive officielle du projet
#                          (https://github.com/Antynea/grub-btrfs), réglages Nébula par défaut.
#   lact (MIT)           : paquet Debian 13 officiel du projet (https://github.com/ilya-zlobintsev/LACT),
#                          somme identique au condensé publié par GitHub pour la version.
# Pour mettre à jour : changer la version ET la somme (vérifiée à la main sur la page de la version).
set -euo pipefail
OUT=${1:?dossier des .deb}
shift
WANT=("$@")
[ "${#WANT[@]}" -gt 0 ] || WANT=(grub-btrfs lact)
mkdir -p "$OUT"
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT

fetch() { # url sha256 destination
	curl -fsSL --retry 3 --proto '=https' -o "$3" "$1"
	echo "$2  $3" | sha256sum -c --quiet - || { echo "✗ somme SHA-256 inattendue pour $1" >&2; exit 1; }
}

want() { local w; for w in "${WANT[@]}"; do [ "$w" = "$1" ] && return 0; done; return 1; }

if want grub-btrfs; then
	GB_VER=4.14
	GB_SUM=4fe2f8a49b39e3e561fc51bbc5a0f81a7222c1e9ef8672e014e0ba3bedad20c6
	fetch "https://github.com/Antynea/grub-btrfs/archive/refs/tags/v$GB_VER.tar.gz" "$GB_SUM" "$W/gb.tar.gz"
	tar xzf "$W/gb.tar.gz" -C "$W"
	S=$W/grub-btrfs-$GB_VER
	P=$W/gb
	install -Dm755 "$S/41_snapshots-btrfs" "$P/etc/grub.d/41_snapshots-btrfs"
	install -Dm644 "$S/config" "$P/etc/default/grub-btrfs/config"
	# réglages Nébula : désactivé tant que l'utilisateur ne l'active pas (Nébula Store › Automatismes),
	# sous-menu en français
	sed -i -e 's|^#GRUB_BTRFS_DISABLE=.*|GRUB_BTRFS_DISABLE="true"|' \
		-e 's|^#GRUB_BTRFS_SUBMENUNAME=.*|GRUB_BTRFS_SUBMENUNAME="Instantanés Nébula OS (restauration)"|' \
		"$P/etc/default/grub-btrfs/config"
	grep -q '^GRUB_BTRFS_DISABLE="true"' "$P/etc/default/grub-btrfs/config" || { echo "✗ config grub-btrfs inattendue" >&2; exit 1; }
	install -Dm755 "$S/grub-btrfsd" "$P/usr/bin/grub-btrfsd"
	install -Dm644 "$S/grub-btrfsd.service" "$P/usr/lib/systemd/system/grub-btrfsd.service"
	install -d "$P/usr/share/man/man8" "$P/usr/share/doc/grub-btrfs"
	gzip -9n <"$S/manpages/grub-btrfs.8.man" >"$P/usr/share/man/man8/grub-btrfs.8.gz"
	gzip -9n <"$S/manpages/grub-btrfsd.8.man" >"$P/usr/share/man/man8/grub-btrfsd.8.gz"
	install -m644 "$S/README.md" "$P/usr/share/doc/grub-btrfs/README.md"
	{
		echo "grub-btrfs $GB_VER — https://github.com/Antynea/grub-btrfs"
		echo "Licence : GPL-3.0 (texte complet ci-dessous). Empaqueté pour Nébula OS sans modification du code."
		echo
		cat "$S/LICENSE"
	} >"$P/usr/share/doc/grub-btrfs/copyright"
	install -d "$P/DEBIAN"
	echo /etc/default/grub-btrfs/config >"$P/DEBIAN/conffiles"
	cat >"$P/DEBIAN/control" <<EOF
Package: grub-btrfs
Version: $GB_VER-1nebula1
Architecture: all
Maintainer: Nebula OS <nebula-os@users.noreply.github.com>
Depends: bash, gawk, btrfs-progs, grub-common
Recommends: inotify-tools
Section: admin
Priority: optional
Homepage: https://github.com/Antynea/grub-btrfs
Description: instantanés Btrfs dans le menu de démarrage GRUB
 Ajoute au menu de démarrage un sous-menu pour démarrer sur un instantané
 Btrfs (snapper) : on peut ainsi revenir à un état précédent même si le
 système ne démarre plus. Activation depuis Nébula Store › Automatismes.
EOF
	dpkg-deb --root-owner-group -Zxz --build "$P" "$OUT/grub-btrfs_${GB_VER}-1nebula1_all.deb" >/dev/null
	echo "✓ grub-btrfs $GB_VER"
fi

if want lact; then
	LACT_VER=0.10.1
	LACT_SUM=44f25c6e95ad6d0fb869b36ae10c593bb22b7d021cd3f1f282cc677ed883248d
	DEB=$OUT/lact_${LACT_VER}-0_amd64.deb
	fetch "https://github.com/ilya-zlobintsev/LACT/releases/download/v$LACT_VER/lact-$LACT_VER-0.amd64.debian-13.deb" "$LACT_SUM" "$DEB"
	[ "$(dpkg-deb --field "$DEB" Package)" = lact ] || { echo "✗ paquet LACT inattendu" >&2; exit 1; }
	echo "✓ lact $LACT_VER"
fi

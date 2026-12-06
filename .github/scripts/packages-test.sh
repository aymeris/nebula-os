#!/bin/bash
# Contrôle des paquets de l'ISO sans construire l'ISO (2 min, conteneur debian:trixie) :
#   1. toutes les listes *.list.chroot s'installent ensemble (simulation apt, dépendances comprises) ;
#   2. les paquets de *.list.binary (copiés sur l'ISO pour l'installateur) existent ;
#   3. les paquets proposés par les outils du store (nebula-helper) existent — avertissement
#      seulement : installOpt ignore déjà ceux qui manquent.
set -euo pipefail
LISTS=livebuild/config/package-lists
TOOLS=store/src/nebulahelper.cpp

export DEBIAN_FRONTEND=noninteractive
cat >/etc/apt/sources.list.d/debian.sources <<'EOF'
Types: deb
URIs: http://deb.debian.org/debian
Suites: trixie trixie-updates trixie-backports
Components: main contrib non-free non-free-firmware
Signed-By: /usr/share/keyrings/debian-archive-keyring.gpg

Types: deb
URIs: http://security.debian.org/debian-security
Suites: trixie-security
Components: main contrib non-free non-free-firmware
Signed-By: /usr/share/keyrings/debian-archive-keyring.gpg
EOF
dpkg --add-architecture i386
apt-get update -qq

# paquets d'une liste live-build (sans commentaires ni lignes vides)
pkgs() { sed -e 's/#.*//' -e 's/[[:space:]]\+/\n/g' "$@" | sed '/^$/d' | sort -u; }

fail=0
missing() { # paquets introuvables (ni réels, ni virtuels fournis par un autre paquet)
	local p
	for p in "$@"; do
		apt-cache show --no-all-versions "$p" >/dev/null 2>&1 && continue
		apt-cache showpkg "$p" 2>/dev/null | sed -n '/^Reverse Provides:/,$p' | tail -n +2 | grep -q . && continue
		echo "$p"
	done
}

echo "── 1. Listes de l'ISO (installation simulée)"
mapfile -t CH < <(pkgs "$LISTS"/*.list.chroot)
echo "${#CH[@]} paquets"
if ! apt-get install --simulate -y "${CH[@]}" >/tmp/sim.txt 2>&1; then
	tail -30 /tmp/sim.txt
	echo "::error::Les listes de paquets de l'ISO ne s'installent pas dans Debian 13"
	fail=1
else
	echo "✓ $(grep -c '^Inst ' /tmp/sim.txt) paquets seraient installés, sans conflit"
fi

echo "── 2. Paquets copiés sur l'ISO pour l'installateur"
mapfile -t BIN < <(pkgs "$LISTS"/*.list.binary)
mapfile -t BAD < <(missing "${BIN[@]}")
if [ "${#BAD[@]}" -gt 0 ] && [ -n "${BAD[0]}" ]; then
	echo "::error::Introuvables : ${BAD[*]}"
	fail=1
else
	echo "✓ ${#BIN[@]} paquets présents"
fi

echo "── 2 bis. Paquets propres aux éditions (Lite, Gaming)"
for e in livebuild/editions/*.list.chroot; do
	[ -f "$e" ] || continue
	mapfile -t ED < <(pkgs "$e")
	if ! apt-get install --simulate -y "${CH[@]}" "${ED[@]}" >/tmp/sim-ed.txt 2>&1; then
		tail -20 /tmp/sim-ed.txt
		echo "::error::Édition $(basename "$e" .list.chroot) : paquets impossibles à installer"
		fail=1
	else
		echo "✓ édition $(basename "$e" .list.chroot) : ${#ED[@]} paquet(s) en plus, sans conflit"
	fi
done

echo "── 3. Paquets proposés par les outils du store"
# chaînes entre guillemets des appels installOpt({…}) / aptInstallFrom(…, {…}) de nebula-helper
mapfile -t OPT < <(tr '\n' ' ' <"$TOOLS" | grep -oP '(installOpt\(|aptInstallFrom\("[^"]*", |kFirmwareBase = )(kFirmwareBase \+ QStringList)?\{\K[^}]*' |
	grep -oP '"\K[^"]+(?=")' |
	grep -E '^[a-z0-9][a-z0-9.+-]+(:i386)?$' | sort -u)
# grub-btrfs et lact viennent du dépôt Nébula (packaging/third-party.sh), pas de Debian
mapfile -t OPT < <(printf '%s\n' "${OPT[@]}" | grep -vxE 'grub-btrfs|lact')
mapfile -t BAD < <(missing "${OPT[@]}")
if [ "${#BAD[@]}" -gt 0 ] && [ -n "${BAD[0]}" ]; then
	echo "::warning::Paquets des outils absents de Debian 13 (ignorés à l'installation) : ${BAD[*]}"
else
	echo "✓ ${#OPT[@]} paquets présents"
fi

[ "$fail" = 0 ] && echo "✓ Paquets de l'ISO OK"
exit "$fail"

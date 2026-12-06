#!/bin/bash
# Crée le dépôt APT de Nébula OS (format « plat ») à partir des paquets .deb :
# Packages, Release, puis InRelease et Release.gpg signés avec la clé du dépôt.
#
#   NEBULA_REPO_KEY="<clé GPG privée>" packaging/make-repo.sh <dossier_debs> <dossier_du_site>
#
# La clé privée n'est jamais dans le dépôt Git : c'est le secret GitHub NEBULA_REPO_KEY.
# Sa partie publique est packaging/nebula-archive-keyring.gpg (installée dans l'ISO).
# Sans clé, le script s'arrête (code 3) : un dépôt non signé serait refusé par apt.
set -euo pipefail
DEBS=${1:?dossier des .deb}
SITE=${2:?dossier du site}
ROOT=$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)

[ -n "${NEBULA_REPO_KEY:-}" ] || { echo "Pas de clé NEBULA_REPO_KEY : dépôt non publié." >&2; exit 3; }
command -v apt-ftparchive >/dev/null || { echo "✗ apt-utils manquant" >&2; exit 1; }

mkdir -p "$SITE"
cp "$DEBS"/*.deb "$SITE"/
cd "$SITE"

apt-ftparchive packages . >Packages
gzip -9kf Packages
apt-ftparchive \
	-o APT::FTPArchive::Release::Origin="Nebula OS" \
	-o APT::FTPArchive::Release::Label="Nebula OS" \
	-o APT::FTPArchive::Release::Suite="stable" \
	-o APT::FTPArchive::Release::Codename="nebula" \
	-o APT::FTPArchive::Release::Architectures="amd64" \
	-o APT::FTPArchive::Release::Description="Mises à jour de Nébula OS" \
	release . >Release

GNUPGHOME=$(mktemp -d)
export GNUPGHOME
trap 'rm -rf "$GNUPGHOME"' EXIT
printf '%s\n' "$NEBULA_REPO_KEY" | gpg --batch --quiet --import
gpg --batch --yes --clearsign -o InRelease Release
gpg --batch --yes --armor --detach-sign -o Release.gpg Release
gpg --export >nebula-archive-keyring.gpg

# Contrôle : la clé qui signe doit être celle livrée dans l'ISO.
if [ -f "$ROOT/packaging/nebula-archive-keyring.gpg" ] &&
	! cmp -s nebula-archive-keyring.gpg "$ROOT/packaging/nebula-archive-keyring.gpg"; then
	FP_SITE=$(gpg --show-keys --with-colons nebula-archive-keyring.gpg | awk -F: '/^fpr/{print $10; exit}')
	FP_ISO=$(gpg --show-keys --with-colons "$ROOT/packaging/nebula-archive-keyring.gpg" | awk -F: '/^fpr/{print $10; exit}')
	[ "$FP_SITE" = "$FP_ISO" ] || { echo "✗ La clé du secret ne correspond pas à packaging/nebula-archive-keyring.gpg" >&2; exit 1; }
fi
gpg --batch --verify InRelease 2>/dev/null || { echo "✗ Signature invalide" >&2; exit 1; }

DEB=$(ls -1 ./nebula-os-core_*.deb 2>/dev/null | head -1 || ls -1 ./*.deb | head -1)
cat >index.html <<EOF
<!doctype html><meta charset="utf-8"><title>Dépôt Nébula OS</title>
<style>body{font:16px system-ui;background:#0b0c1a;color:#eef0fb;max-width:720px;margin:60px auto;padding:0 20px}
code,pre{background:#1a1c33;padding:2px 6px;border-radius:6px}pre{padding:14px;overflow:auto}</style>
<h1>Dépôt de mises à jour Nébula OS</h1>
<p>Ce dépôt est déjà activé sur Nébula OS : les nouvelles versions arrivent par
« Mises à jour » dans Nébula Store. Dernier paquet : <code>$(basename "$DEB")</code>.</p>
<p>Pour l'ajouter à la main :</p>
<pre>sudo curl -fsSLo /usr/share/keyrings/nebula-archive-keyring.gpg \\
  https://aymeris.github.io/nebula-os/nebula-archive-keyring.gpg
sudo cp /usr/share/nebula/nebula.sources /etc/apt/sources.list.d/</pre>
EOF
touch .nojekyll
ls -la
echo "✓ Dépôt prêt dans $SITE"

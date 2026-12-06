#!/bin/bash
# Publie les ISO des runs « Construire l'ISO » dans une Release GitHub (appelé par release.yml).
#   TAG=v1.0 RUN_standard=<id> [RUN_lite=<id>] [RUN_gaming=<id>] GH_TOKEN=… release-upload.sh
# Pour chaque édition : empreinte vérifiée, ISO découpée en morceaux de 1900 Mio, fichier
# SHA256SUMS (ISO complète + morceaux), torrent multi-fichiers avec « web seed » vers la Release.
set -euo pipefail
[[ "$TAG" =~ ^v[0-9]+\.[0-9]+(\.[0-9]+)?$ ]] || { echo "✗ version invalide : $TAG" >&2; exit 1; }
[[ "${RUN_standard:-}" =~ ^[0-9]+$ ]] || { echo "✗ run de l'ISO Standard manquant" >&2; exit 1; }
VER=${TAG#v}
REPO=$GITHUB_REPOSITORY
TRACKERS="udp://tracker.opentrackr.org:1337/announce,udp://open.demonii.com:1337/announce,udp://tracker.torrent.eu.org:451/announce"

# Release créée sur le commit qui a produit l'ISO Standard (jeton GITHUB_TOKEN : ne relance pas la CI)
SHA=$(gh run view "$RUN_standard" --repo "$REPO" --json headSha -q .headSha)
if ! gh release view "$TAG" --repo "$REPO" >/dev/null 2>&1; then
	sed "s/@VER@/$VER/g" .github/release-notes.md >/tmp/notes.md
	gh release create "$TAG" --repo "$REPO" --title "Nébula OS $VER" --notes-file /tmp/notes.md --target "$SHA"
fi

for e in standard lite gaming; do
	var=RUN_$e
	run=${!var:-}
	[ -n "$run" ] || continue
	[[ "$run" =~ ^[0-9]+$ ]] || { echo "✗ numéro de run invalide pour $e" >&2; exit 1; }
	echo "── Édition $e (run $run)"
	W=$(mktemp -d -p "$PWD")
	gh run download "$run" --repo "$REPO" -n nebula-os-iso -D "$W/dl"
	(cd "$W/dl" && sha256sum -c SHA256SUMS)
	ISO=$(find "$W/dl" -maxdepth 1 -name '*.iso' | head -1)
	case "$e" in
	standard) [[ $(basename "$ISO") == nebula-os-amd64* ]] ;;
	*) [[ $(basename "$ISO") == nebula-os-$e-* ]] ;;
	esac || { echo "✗ le run $run ne contient pas l'édition $e ($(basename "$ISO"))" >&2; exit 1; }

	BASE=nebula-os-$VER-$e
	mkdir -p "$W/$TAG"
	echo "$(cut -d' ' -f1 "$W/dl/SHA256SUMS")  $BASE.iso" >"$W/$BASE.sha256"
	split -b 1900M -d -a 1 "$ISO" "$W/$TAG/$BASE.iso.part"
	rm -rf "$W/dl"
	(cd "$W/$TAG" && sha256sum "$BASE".iso.part*) >>"$W/$BASE.sha256"

	# torrent : nom = version, pour que le web seed pointe vers …/releases/download/<version>/<morceau>
	mktorrent -l 22 -n "$TAG" -a "$TRACKERS" -w "https://github.com/$REPO/releases/download/" \
		-c "Nébula OS $VER ($e) — rassembler les morceaux : voir la page de la Release" \
		-o "$W/$BASE.torrent" "$W/$TAG"

	gh release upload "$TAG" --repo "$REPO" --clobber "$W/$TAG"/* "$W/$BASE.sha256" "$W/$BASE.torrent"
	rm -rf "$W"
	df -h / | tail -1
done
echo "✓ Release $TAG : https://github.com/$REPO/releases/tag/$TAG"

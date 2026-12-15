#!/usr/bin/env bash
# Usage: tools/pack-launcher.sh [release/AmberLauncher-v1.0]
# Upload the contents of release/Launcher to the updater root, manifest last.
set -euo pipefail

repo=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)
if (( $# > 1 )); then
    echo "Usage: $0 [release-directory]" >&2
    exit 1
elif (( $# )); then
    packages=$(realpath "$1")
else
    name=AmberLauncher
    if tag=$(git -C "$repo" describe --tags --abbrev=0 HEAD 2>/dev/null); then
        name+="-${tag//\//-}"
    fi
    packages="$repo/release/$name"
fi

cd "$repo"
name=$(basename "$packages")
prefix="$packages/$name"
# build-release.sh creates the source ZIP with git archive. Its comment
# records the exact tree used for all targets, even after HEAD advances.
revision=$(unzip -z "$prefix-source.zip" | tail -n 1)
[[ $revision =~ ^[0-9a-f]{40,64}$ ]] || { echo "Missing Git revision in source ZIP" >&2; exit 1; }
build=$(git show "$revision:include/version.h" | awk '$2=="BUILD_NUMBER" {gsub(/"/,"",$3); print $3}')
[[ $build =~ ^[0-9]+$ ]] || { echo "Missing release build number" >&2; exit 1; }

mkdir -p release
work=$(mktemp -d release/.launcher-XXXXXX)
trap 'rm -rf -- "$work"' EXIT
mkdir "$work/tree" "$work/upload"
git archive "$revision" Data/Launcher Scripts/Launcher | tar -xf - -C "$work/tree"

extract_target() {
    local target=$1 binary=$2
    local archive="$prefix-$target.zip"
    unzip -p "$archive" "$name-$target/$binary" > "$work/tree/$binary"
    if [[ $target == linux-* ]]; then
        chmod 755 "$work/tree/$binary"
        unzip -p "$archive" "$name-$target/$binary.ico" > "$work/tree/$binary.ico"
    fi
}
extract_target windows-x64 AmberLauncher.exe
extract_target linux-x64 AmberLauncher
extract_target linux-arm64 AmberLauncher_arm64
if [[ -f $prefix-windows-arm64.zip ]]; then
    extract_target windows-arm64 AmberLauncher_arm64.exe
fi

# Let the manifest generator own the exclusions (offline ZIPs, localisation).
# Publish exactly the files it hashed, without carrying over old output.
manifest=al_manifest.json
tools/generate_al_manifest.sh "$work/tree/$manifest" "$build"
(
    cd "$work/tree"
    jq -j '.files[].path + "\u0000"' "$manifest" |
        tar --null -T - -cf - | tar -xf - -C ../upload
    mv "$manifest" ../upload/
)
dest=release/Launcher
if [[ -e $dest ]]; then
    [[ -f $dest/$manifest && ! -L $dest ]] || { echo "Unexpected output directory: $dest" >&2; exit 1; }
    # Atomic directory swap on Linux (GNU coreutils with mv --exchange).
    mv -T --exchange "$work/upload" "$dest"
else
    mv -T "$work/upload" "$dest"
fi
echo "Ready: $dest/ (commit $revision, build $build, $(jq '.files | length' "$dest/$manifest") files plus manifest)"

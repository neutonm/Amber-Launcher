#!/usr/bin/env bash
# Run against the assembled update tree, using the same revision as build-release.sh.
# Usage: ./tools/generate_al_manifest.sh /path/to/al_manifest.json [build-number]
set -euo pipefail

if (( $# < 1 || $# > 2 )); then
    echo "Usage: $0 path/to/al_manifest.json [build-number]" >&2
    exit 1
fi

manifest=$(realpath "$1")
root_dir=$(dirname "$manifest")
repo=$(cd "$(dirname "$0")/.." && pwd)
# Match the two values compared by the client. An independent counter can
# leave clients permanently behind (or ahead of) the published build.
version=$(awk '$1=="LAUNCHER_VERSION" {print $NF}' "$root_dir/Scripts/Launcher/_const.lua")
build=${2:-$(awk '$2=="BUILD_NUMBER" {gsub(/"/,"",$3); print $3}' "$repo/include/version.h")}
[[ $version =~ ^[0-9]+$ && $build =~ ^[0-9]+$ ]] || {
    echo "Missing or invalid launcher version/build" >&2
    exit 1
}

declare -A platforms=(
    [AmberLauncher]=linux-x64
    [AmberLauncher_arm64]=linux-arm64
    [AmberLauncher.exe]=windows-x64
    [AmberLauncher_arm64.exe]=windows-arm64
    [AmberLauncher.ico]=linux-x64
    [AmberLauncher_arm64.ico]=linux-arm64
)

tmp=$(mktemp "$manifest.XXXXXX")
trap 'rm -f -- "$tmp"' EXIT
cd "$root_dir"
{
    find Data/Launcher Scripts/Launcher -type f -print0
    for name in "${!platforms[@]}"; do
        if [[ -f $name ]]; then printf '%s\0' "$name"; fi
    done
} | LC_ALL=C sort -z | while IFS= read -r -d '' rel; do
    # Localisation is distributed independently. Bundled ZIPs are offline fallbacks.
    case "$rel" in
        Data/Launcher/Logs/*) continue ;;
        Data/Launcher/Localisation/*|Data/Launcher/Archives/mm7_core-*.zip) continue ;;
        Data/Launcher/Archives/mm7_shared-*.zip|Data/Launcher/Archives/amber_mod-*.zip) continue ;;
    esac
    # Catch stale pre-suffix ARM builds before publishing them as x64.
    platform=${platforms[$rel]-}
    if [[ -n $platform && $rel != *.ico ]]; then
        case "$platform:$(LC_ALL=C file -b "$rel")" in
            linux-x64:ELF*64-bit*x86-64*|linux-arm64:ELF*64-bit*aarch64*) ;;
            windows-x64:PE32+*x86-64*|windows-arm64:PE32+*Aarch64*|windows-arm64:PE32+*ARM64*) ;;
            *) echo "Wrong executable format for $rel ($platform)" >&2; exit 1 ;;
        esac
    fi
    sha256=$(sha256sum "$rel")
    jq -nc --arg path "$rel" --arg sha "${sha256%% *}" --argjson size "$(stat -c%s "$rel")" \
        --arg platform "$platform" \
        '{path:$path, sha256:$sha, size:$size} + (if $platform == "" then {} else {platform:$platform} end)'
done | jq -s --arg generated "$(date -u +'%Y-%m-%dT%H:%M:%SZ')" \
    --argjson version "$version" --argjson build "$build" \
    '{schema:"com.example.launcher/manifest-v3", generated:$generated,
      launcher:{version:$version, build:$build}, files:.}' > "$tmp"
chmod 644 "$tmp"
mv "$tmp" "$manifest"
echo "$manifest updated to version $version, build $build"

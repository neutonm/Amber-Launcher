#!/usr/bin/env bash

# Generates or updates a game manifest; release-files.txt optionally filters files
# Usage: ./generate_game_manifest.sh source_dir manifest.json
# Include list: relative files, directories or globs; blank lines and # comments are ignored
# Prefix exclusions with ! (e.g. !Data/new.lod, !Logs/, !*.bak). They always win.
# Exclusion globs match the whole relative path, including /, and ignore case.
# With exclusions alone, scan the source directory as if no list were present.
# Keep the previous JSON to advance its build. Scripts/manifest.lua sets the release.
# Needs:  jq, sha256sum, GNU findutils, GNU coreutils (stat)

set -euo pipefail

readonly INCLUDE_FILE="release-files.txt"

if [[ $# -ne 2 ]]; then
  echo "Usage: $0 source_dir manifest.json" >&2
  exit 1
fi

if [[ ! -d "$1" ]]; then
  echo "Source directory does not exist: $1" >&2
  exit 1
fi

root_dir=$(realpath "$1")
include_file="$root_dir/$INCLUDE_FILE"
manifest=$(realpath -m "$2")

mkdir -p "$(dirname "$manifest")"

# If manifest doesn’t exist → create a skeleton
if [[ ! -f "$manifest" ]]; then
  cat >"$manifest" <<EOF
{
  "schema": "com.example.launcher/manifest-v2",
  "generated": null,
  "launcher": { "version": 16777216, "build": 0 },
  "files": []
}
EOF
  echo "Created new manifest: $manifest"
fi

# Packages without a release script keep their existing version.
version=$(jq -er '.launcher.version' "$manifest")
build=$(jq -er '(.launcher.build // 0) | select(type == "number" and . == floor and . >= 0 and . < 2147483647) + 1' "$manifest")

tmp_files=$(mktemp)
trap 'rm -f "$tmp_files" "${manifest}.tmp"' EXIT

shopt -s nullglob

includes=()
excludes=()
if [[ -f "$include_file" ]]; then
  while IFS= read -r pattern || [[ -n "$pattern" ]]; do
    pattern=${pattern%$'\r'}
    [[ -z "$pattern" || "$pattern" == \#* ]] && continue
    path=${pattern#!}
    case "/$path/" in
      //*|*/../*)
        echo "Expected a nonempty relative path: $pattern" >&2
        exit 1
        ;;
    esac
    if [[ "$pattern" == !* ]]; then
      path=${path%/}
      excludes+=("${path,,}")
    else
      includes+=("$pattern")
    fi
  done < "$include_file"
fi

excluded() {
  local rel=${1,,} pattern
  # MMExtension regenerates Data/new.lod at runtime.
  case "$rel" in data/new.lod|generate_game_manifest.sh) return 0 ;; esac
  for pattern in "${excludes[@]}"; do
    [[ "$rel" == $pattern || "$rel" == $pattern/* ]] && return 0
  done
  return 1
}

scan() {
  local pattern path matched
  local IFS=

  if [[ ! -f "$include_file" || ( ${#includes[@]} == 0 && ${#excludes[@]} -gt 0 ) ]]; then
    find "$root_dir" -mindepth 1 \( -name '.*' -prune \) -o -type f -print0
    return
  fi

  for pattern in "${includes[@]}"; do
    matched=false
    for path in "$root_dir"/$pattern; do
      [[ -e "$path" ]] || continue
      path=$(realpath "$path")
      if [[ "$path" != "$root_dir" && "$path" != "$root_dir/"* ]]; then
        echo "Include path is outside source directory: $pattern" >&2
        return 1
      fi
      if [[ -d "$path" ]]; then
        find "$path" -type f -print0
      elif [[ -f "$path" ]]; then
        printf '%s\0' "$path"
      else
        continue
      fi
      matched=true
    done
    if [[ "$matched" == false ]]; then
      echo "No files or directory match: $pattern" >&2
      return 1
    fi
  done
}

# Run the loop in this shell so it retains the packed version.
shopt -s lastpipe
scan | LC_ALL=C sort -zu |
while IFS= read -r -d '' f; do
  case "$f" in */.al-download/*|*/.downloaded) continue ;; esac
  [[ "$f" == "$manifest" || "$f" == "${manifest}.tmp" ||
     "$f" == "$tmp_files" || "$f" == "$include_file" ]] && continue
  rel="${f#$root_dir/}"
  excluded "$rel" && continue
  if [[ "${rel,,}" == "scripts/manifest.lua" ]]; then
    # Read the literal version without executing game code.
    release=$(sed -nE "s/^[[:space:]]*version[[:space:]]*=[[:space:]]*['\"]v?([0-9.]+)['\"][[:space:]]*,?[[:space:]]*(--.*)?$/\\1/p" "$f")
    if [[ ! "$release" =~ ^([0-9]{1,3})\.([0-9]{1,4})(\.([0-9]{1,4}))?$ ]]; then
      echo "Invalid or missing release version in $rel" >&2
      exit 1
    fi
    major=$((10#${BASH_REMATCH[1]}))
    minor=$((10#${BASH_REMATCH[2]}))
    patch=$((10#${BASH_REMATCH[4]:-0}))
    if (( major > 127 || minor > 4095 || patch > 4095 )); then
      echo "Release version out of range: $release" >&2
      exit 1
    fi
    version=$(( (major << 24) | (minor << 12) | patch ))
  fi
  sha256=$(sha256sum < "$f" | awk '{print $1}')
  size=$(stat -c%s "$f")

  jq -nc --arg path "$rel" --arg sha "$sha256" --argjson size "$size" \
     '{path:$path, sha256:$sha, size:$size}' >> "$tmp_files"
done

jq \
  --arg generated "$(date -u +'%Y-%m-%dT%H:%M:%SZ')" \
  --argjson build "$build" \
  --argjson version "$version" \
  --slurpfile files "$tmp_files" \
  '.generated        = $generated
   | .launcher.version = $version
   | .launcher.build   = $build
   | .files           = $files' \
  "$manifest" > "${manifest}.tmp"

mv "${manifest}.tmp" "$manifest"

echo "$(basename "$manifest") updated → version ${release:-$version}, build ${build}"
echo "Scanned: $root_dir"

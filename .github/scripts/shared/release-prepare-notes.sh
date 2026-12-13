#!/usr/bin/env bash
# Write the release version and GitHub release body to GITHUB_OUTPUT.

set -euo pipefail

: "${GITHUB_OUTPUT:?}"
: "${GITHUB_REF:?}"

version="${GITHUB_REF#refs/tags/}"
script_dir=$(cd "$(dirname "$0")" && pwd)
notes=$("$script_dir/release-extract-changelog.sh" "$version" CHANGELOG.md)
if [[ -z "$notes" ]]; then
  notes="_See [CHANGELOG.md](https://github.com/devmuaz/CoreDeck/blob/main/CHANGELOG.md) for details._"
fi

export version notes
body=$(python3 "$script_dir/release-render-notes.py")

{
  echo "version=${version}"
  echo "body<<__EOF__"
  printf '%s\n' "$body"
  echo "__EOF__"
} >> "$GITHUB_OUTPUT"

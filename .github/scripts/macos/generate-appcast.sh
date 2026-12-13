#!/usr/bin/env bash
set -euo pipefail

if [[ -z "${COREDECK_SPARKLE_PUBLIC_KEY:-}" && -z "${COREDECK_SPARKLE_PRIVATE_KEY:-}" ]]; then
  echo '::warning::Sparkle update signing is unconfigured. This release will use manual macOS downloads.'
  exit 0
fi

: "${COREDECK_SPARKLE_PUBLIC_KEY:?Set the repository variable to the Sparkle public key}"
: "${COREDECK_SPARKLE_PRIVATE_KEY:?Set the repository secret to the matching Sparkle private key}"
: "${ASSET_NAME:?}"
: "${GITHUB_REPOSITORY:?}"
: "${GITHUB_REF_NAME:?}"

if [[ ! "${GITHUB_REF_NAME}" =~ ^v[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
  echo '::error::Sparkle appcasts require a stable vX.Y.Z release tag.'
  exit 1
fi

tools=$(<build/sparkle-tools-path.txt)
appcast="release/${ASSET_NAME%.dmg}.xml"
download_url="https://github.com/${GITHUB_REPOSITORY}/releases/download/${GITHUB_REF_NAME}/${ASSET_NAME}"
printf '%s\n' "$COREDECK_SPARKLE_PRIVATE_KEY" | env -u COREDECK_SPARKLE_PRIVATE_KEY "$tools/generate_appcast" --ed-key-file - \
  --download-url-prefix "${download_url%/*}/" --maximum-deltas 0 --link https://coredeck.dev \
  -o "$appcast" release
printf '%s\n' "$COREDECK_SPARKLE_PRIVATE_KEY" | env -u COREDECK_SPARKLE_PRIVATE_KEY "$tools/sign_update" --verify --ed-key-file - "$appcast"
unset COREDECK_SPARKLE_PRIVATE_KEY

# Confirm that the key used for signing matches the public key baked into the app.
openssl="$(brew --prefix openssl@3)/bin/openssl"
if [[ ! -x "$openssl" ]]; then
  brew install openssl@3
fi
python3 "$(dirname "${BASH_SOURCE[0]}")/verify-appcast.py" \
  "$appcast" "$download_url" "${GITHUB_REF_NAME#v}" "$openssl"

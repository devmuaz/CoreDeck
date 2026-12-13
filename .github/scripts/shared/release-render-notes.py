"""Render the Markdown body for a GitHub release."""

import os

RELEASE_TEMPLATE = """### CoreDeck __VERSION__

A new CoreDeck release is available. Here's what's changed in this version.

> [!IMPORTANT]
> **macOS users who installed CoreDeck from a DMG:** If you’re running a version older than [v0.18.0](https://github.com/devmuaz/CoreDeck/releases/tag/v0.18.0), download and install **v0.18.0 or later** manually once to enable in-app updates. After that, Sparkle lets you download future stable releases directly in CoreDeck. Choose **Restart to Update** in the menu bar when an update is ready.

### What's New
__NOTES__

---

Download the appropriate version for your platform:

**Windows (x86-64):**
- `coredeck-windows-x86-64.msi` - Professional installer (recommended)
- `coredeck-windows-x86-64.zip` - Portable version

**macOS (Apple Silicon):** `coredeck-darwin-arm64.dmg`

**macOS (Intel):** `coredeck-darwin-x86-64.dmg`

**Linux (x86-64):** `coredeck-linux-x86-64.tar.gz`

**Linux (ARM64):** `coredeck-linux-arm64.tar.gz`

Each artifact has an accompanying `.sha256` file for download verification.

### Installation
**Windows:** Double-click the MSI to install, or extract the ZIP and run CoreDeck.exe directly.

**macOS:** Open the DMG and drag `CoreDeck.app` into your Applications folder.

**Linux:** Extract the archive and run the `CoreDeck` executable.

### Troubleshooting (macOS)
If the app won't open after copying it out of the DMG, remove the quarantine attribute:
```bash
xattr -cr /Applications/CoreDeck.app
```
"""


def main() -> None:
    body = RELEASE_TEMPLATE.replace("__VERSION__", os.environ["version"])
    body = body.replace("__NOTES__", os.environ["notes"])
    print(body, end="")


if __name__ == "__main__":
    main()

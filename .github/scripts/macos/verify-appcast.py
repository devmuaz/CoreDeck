"""Verify the Sparkle release metadata and DMG signature."""

import base64
import os
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
from pathlib import Path


def main() -> None:
    appcast, download_url, version, openssl = sys.argv[1:]
    path = Path(appcast)
    namespace = "http://www.andymatuschak.org/xml-namespaces/sparkle"
    items = ET.parse(path).findall("./channel/item")
    if (
        len(items) != 1
        or items[0].findtext(f"{{{namespace}}}shortVersionString") != version
    ):
        sys.exit("Sparkle appcast must describe exactly this release.")

    enclosure = items[0].find("enclosure")
    if enclosure is None or enclosure.get("url") != download_url:
        sys.exit("Sparkle appcast does not point to the signed DMG for this release.")
    signature = enclosure.get(f"{{{namespace}}}edSignature", "")

    with tempfile.TemporaryDirectory() as directory:
        public_key = Path(directory) / "ed25519.der"
        # DER SubjectPublicKeyInfo for a raw Ed25519 public key.
        key_prefix = bytes.fromhex("302a300506032b6570032100")
        key_bytes = base64.b64decode(
            os.environ["COREDECK_SPARKLE_PUBLIC_KEY"], validate=True
        )
        public_key.write_bytes(key_prefix + key_bytes)

        signature_path = Path(directory) / "signature"
        signature_path.write_bytes(base64.b64decode(signature, validate=True))
        subprocess.run(
            [
                openssl,
                "pkeyutl",
                "-verify",
                "-pubin",
                "-keyform",
                "DER",
                "-inkey",
                str(public_key),
                "-rawin",
                "-in",
                str(path.with_suffix(".dmg")),
                "-sigfile",
                str(signature_path),
            ],
            check=True,
        )


if __name__ == "__main__":
    main()

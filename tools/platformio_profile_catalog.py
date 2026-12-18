"""Build the bundled profile catalog and compressed dashboard for Founder."""

import os
import subprocess
import sys
from pathlib import Path

Import("env")

project = Path(env.subst("$PROJECT_DIR"))
destination = Path(env.subst("$BUILD_DIR")) / "grova_generated"
if env.subst("$PIOENV") == "grova_founder_s3_signed":
    sys.path.insert(0, str(project / "tools"))
    from manifest_signature import write_publisher_header
    sys.path.pop(0)
    publisher = os.environ.get("GROVA_OTA_PUBLISHER_KEY")
    if not publisher:
        raise ValueError("Signed Founder build requires GROVA_OTA_PUBLISHER_KEY (OpenSSH Ed25519 public key path)")
    destination.mkdir(parents=True, exist_ok=True)
    write_publisher_header(Path(publisher), destination / "ota_publisher.h")
for generator in ("embed_profile_catalog.py", "embed_dashboard.py"):
    subprocess.run([env.subst("$PYTHONEXE"), str(project / "tools" / generator), str(destination)], check=True)
env.Append(CPPPATH=[str(destination)])

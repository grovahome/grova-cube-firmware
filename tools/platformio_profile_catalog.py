"""Prepare Founder assets, publisher configuration and the pinned OTA updater."""

import os
import subprocess
import sys
from pathlib import Path

Import("env")

# The signed receiver intentionally reports the same hardware build environment
# as the standard application. Keep the actual target available for compile checks.
target = env.subst("$PIOENV")
env.Append(CPPDEFINES=[("GROVA_PLATFORMIO_TARGET", env.StringifyMacro(target))])
project = Path(env.subst("$PROJECT_DIR"))
destination = Path(env.subst("$BUILD_DIR")) / "grova_generated"
sys.path.insert(0, str(project / "tools"))
from founder_updater import founder_updater
from manifest_signature import write_publisher_header
if target == "grova_founder_s3_access":
    from founder_https import prepare_access_build
sys.path.pop(0)


def build_updater(build_env, node):
    original = Path(node.srcnode().get_abspath())
    if original.parts[-3:] != ("Update", "src", "Updater.cpp"):
        return node
    generated = destination / "FounderUpdater.cpp"
    content = founder_updater(original.read_text(encoding="utf-8"))
    if not generated.exists() or generated.read_text(encoding="utf-8") != content:
        generated.write_text(content, encoding="utf-8")
    return build_env.File(str(generated))


env.AddBuildMiddleware(build_updater, "*Updater.cpp")
if target == "grova_founder_s3_access":
    prepare_access_build(destination)
if target == "grova_founder_s3_signed":
    publisher = os.environ.get("GROVA_OTA_PUBLISHER_KEY")
    if not publisher:
        raise ValueError("Signed Founder build requires GROVA_OTA_PUBLISHER_KEY (OpenSSH Ed25519 public key path)")
    destination.mkdir(parents=True, exist_ok=True)
    write_publisher_header(Path(publisher), destination / "ota_publisher.h")
for generator in ("embed_profile_catalog.py", "embed_dashboard.py"):
    subprocess.run([env.subst("$PYTHONEXE"), str(project / "tools" / generator), str(destination)], check=True)
env.Append(CPPPATH=[str(destination)])

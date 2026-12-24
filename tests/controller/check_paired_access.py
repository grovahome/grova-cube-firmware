"""Exercise the paired application with disposable clients. Requires libsodium-dev and cryptography."""
import json
from pathlib import Path
import subprocess
import sys

from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey

from app_harness import app_command

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "tests")]
from host_build import build_directory
from paired_mqtt_command import public_hex, sign_command


def main():
    with build_directory("grova-paired-") as temp:
        wifi = temp / "paired-wifi"
        subprocess.run(["g++", "-std=c++17", "-DGROVA_FOUNDER_APP=1", "-DGROVA_PAIRED_ACCESS=1",
                        '-DGROVA_FIRMWARE_VERSION="access-lab.20261224.566"',
                        "-Itests/host/wifi_include", "-Itests/host/include", "-Isrc", "-Iinclude",
                        "tests/controller/wifi_identity_test.cpp", "tests/controller/wifi_glue.cpp",
                        "src/modules/wifi_ota.cpp", "src/modules/rest_mode.cpp", "-o", wifi],
                       cwd=ROOT, check=True)
        subprocess.run([wifi, "--paired-access"], cwd=ROOT, check=True)
        binary = temp / "paired"
        subprocess.run(app_command(ROOT, temp, binary, paired=True), cwd=ROOT, check=True)
        client = Ed25519PrivateKey.generate()
        # The application harness supplies this deterministic board, boot and epoch.
        board, boot = "grova-core-563412000000", "0001020304050607"
        message = json.dumps(dict(cmd="set_rest_mode", enabled=False, boot_session_id=boot,
                                  cmd_id="paired-run", expires_at_s=1800000010)).encode()
        frame = temp / "command.bin"
        frame.write_bytes(sign_command(client, board, boot, 4, 17, message))
        subprocess.run([binary, "--paired-access", public_hex(client), frame], cwd=ROOT, check=True)


if __name__ == "__main__":
    main()

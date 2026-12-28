"""Exercise the paired application with disposable clients. Requires libsodium, mbedTLS, OpenSSL and cryptography."""
import argparse
import json
import os
from pathlib import Path
import select
import subprocess
import sys

from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey

from app_harness import app_command

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "tests")]
from host_build import build_directory
from founder_https import generate, write_header
from measure_paired_https import measure
from paired_mqtt_command import public_hex, sign_command


def browser_check(binary, temp, ca, browser, metadata):
    # Both locations are private to the disposable browser process. Chromium
    # uses different Linux NSS database paths depending on the release.
    home = temp / "browser-home"
    for folder in (home / ".pki/nssdb", home / ".local/share/pki/nssdb"):
        folder.mkdir(parents=True, mode=0o700)
        db = ["certutil", "-d", f"sql:{folder}"]
        subprocess.run([*db, "-N", "--empty-password"], check=True, timeout=10)
        subprocess.run([*db, "-A", "-t", "C,,", "-n", "Fixture", "-i", ca], check=True, timeout=10)

    with subprocess.Popen([binary, "--paired-browser"], cwd=ROOT, stdout=subprocess.PIPE, text=True) as server:
        try:
            if not select.select([server.stdout], [], [], 10)[0]:
                raise RuntimeError("Paired test server startup timeout")
            ready, port = server.stdout.readline().strip().split()
            if ready != "READY" or not port.isdecimal() or not 1 <= int(port) <= 65535:
                raise RuntimeError("Invalid paired test endpoint")
            report = measure("127.0.0.1", ca, metadata["cube_id"], metadata["certificate_sha256"],
                             "grova2", "cd" * 16, port=int(port))
            samples = report["samples"]
            assert samples["concurrent"]["active"] == 2 and samples["after"]["established"] == 4
            assert samples["after"]["min_worker_stack_bytes"] is None
            assert all(samples["after"][key] == 0 for key in ("setup_errors", "failed", "timeouts"))
            print("Two concurrent verified HTTPS sessions, slot reuse and handshake metrics passed", flush=True)
            command = ["node", "tests/controller/check_https_ui.cjs", port, home]
            if browser:
                command.append(browser)
            subprocess.run(command, cwd=ROOT, check=True, timeout=100)
        finally:
            server.terminate()
            try:
                server.wait(timeout=5)
            except subprocess.TimeoutExpired:
                server.kill()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--browser", nargs="?", const="", help="Also test native HTTPS in Chromium on Linux")
    args = parser.parse_args()
    with build_directory("grova-paired-") as temp:
        wifi = temp / "paired-wifi"
        subprocess.run(["g++", "-std=c++17", "-DGROVA_FOUNDER_APP=1", "-DGROVA_PAIRED_ACCESS=1",
                        '-DGROVA_FIRMWARE_VERSION="access-lab.20261228.578"',
                        "-Itests/host/wifi_include", "-Itests/host/include", "-Isrc", "-Iinclude",
                        "tests/controller/wifi_identity_test.cpp", "tests/controller/wifi_glue.cpp",
                        "src/modules/wifi_ota.cpp", "src/modules/rest_mode.cpp", "-o", wifi],
                       cwd=ROOT, check=True)
        subprocess.run([wifi, "--paired-access"], cwd=ROOT, check=True)
        binary = temp / "paired"
        client = Ed25519PrivateKey.generate()
        # The application harness supplies this deterministic board, boot and epoch.
        board, boot = "grova-core-563412000000", "0001020304050607"
        tls = temp / "https"
        generate(tls, board, ips=("127.0.0.1",), dns=("grova.local",))
        metadata = write_header(tls, temp / "grova_https.h")
        subprocess.run(app_command(ROOT, temp, binary, paired=True), cwd=ROOT, check=True)
        message = json.dumps(dict(cmd="set_rest_mode", enabled=False, boot_session_id=boot,
                                  cmd_id="paired-run", expires_at_s=1800000010)).encode()
        frame = temp / "command.bin"
        frame.write_bytes(sign_command(client, board, boot, 4, 17, message))
        subprocess.run([binary, "--paired-access", public_hex(client), frame], cwd=ROOT, check=True,
                       env=dict(os.environ, FOUNDER_TEST_CA=str(tls / "ca.pem")))
        if args.browser is not None:
            browser_check(binary, temp, tls / "ca.pem", args.browser, metadata)


if __name__ == "__main__":
    main()

"""Exercise the local HTTPS credential workflow with disposable identities and in-memory TLS."""

from datetime import timedelta
import json
import os
from pathlib import Path
import shutil
import ssl
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

from cryptography import x509
from cryptography.hazmat.primitives import hashes

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import founder_https as https


BOARD = "grova-core-001122AABBCC"


def handshake(folder, hostname, ca):
    """Use the host's normal certificate and hostname checks with no listening socket."""
    server = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    server.load_cert_chain(folder / "cert.pem", folder / "key.pem")
    client = ssl.create_default_context(cafile=str(ca))
    client_input, client_output = ssl.MemoryBIO(), ssl.MemoryBIO()
    server_input, server_output = ssl.MemoryBIO(), ssl.MemoryBIO()
    caller = client.wrap_bio(client_input, client_output, server_hostname=hostname)
    peer = server.wrap_bio(server_input, server_output, server_side=True)
    for _ in range(10):
        for endpoint, source, target in ((caller, client_output, server_input), (peer, server_output, client_input)):
            try:
                endpoint.do_handshake()
            except ssl.SSLWantReadError:
                pass
            if source.pending:
                target.write(source.read())
        if caller.cipher() and peer.cipher() and caller.version() and peer.version():
            return caller.getpeercert(binary_form=True)
    raise AssertionError("TLS handshake did not finish")


@unittest.skipUnless(shutil.which("g++"), "Profile checks require the native C++ compiler")
class FounderBuildProfileTest(unittest.TestCase):
    def compile_profile(self, target, *flags, reported=None, version=None, expect_ok=False):
        paired = target == "grova_founder_s3_access"
        reported = reported or (target if paired else "grova_founder_s3")
        version = version or ("access-lab.test" if paired else "founder-dev.test")
        command = ["g++", "-std=gnu++11", "-fsyntax-only", "-x", "c++", "-Isrc",
                   f'-DGROVA_PLATFORMIO_TARGET="{target}"', f'-DGROVA_BUILD_ENV="{reported}"',
                   f'-DGROVA_FIRMWARE_VERSION="{version}"', "-DGROVA_FOUNDER_APP=1", *flags, "-"]
        result = subprocess.run(command, cwd=ROOT, input='#include "controller/build_profile.h"\n',
                                text=True, capture_output=True, timeout=10)
        self.assertEqual(result.returncode == 0, expect_ok, result.stderr or str(command))

    def test_only_matching_target_and_features_compile(self):
        standard, signed, paired = "grova_founder_s3", "grova_founder_s3_signed", "grova_founder_s3_access"
        ota, access = "-DGROVA_SIGNED_OTA=1", "-DGROVA_PAIRED_ACCESS=1"
        for target in (standard, signed, paired):
            for flags, expected in (((), standard), ((ota,), signed), ((access,), paired), ((ota, access), None)):
                with self.subTest(target=target, flags=flags):
                    self.compile_profile(target, *flags, expect_ok=target == expected)
        self.compile_profile(paired, access, version="founder-dev.test")
        self.compile_profile(paired, access, reported=standard)
        self.compile_profile(standard, version="access-lab.test")
        self.compile_profile(signed, ota, reported=paired)
        self.compile_profile(signed, "-DGROVA_SIGNED_OTA=0")
        self.compile_profile(paired, "-DGROVA_PAIRED_ACCESS=0")
        self.compile_profile(standard, "-DGROVA_FOUNDER_BRINGUP=1")
        self.compile_profile(standard, "-UGROVA_FOUNDER_APP")


class FounderHttpsTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.folder = self.root / "current"
        self.header = self.root / "generated" / "grova_https.h"
        self.meta = https.generate(self.folder, BOARD, ["10.0.0.4"], ["core.example.test"])
        self.leaf = x509.load_pem_x509_certificate((self.folder / "cert.pem").read_bytes())

    def test_setup_ip_station_ip_and_both_dns_names(self):
        self.assertEqual(self.meta["cube_id"], BOARD)
        self.assertEqual(self.meta["names"], [BOARD.lower() + ".local", "192.168.4.1", "10.0.0.4", "core.example.test"])
        self.assertEqual(self.meta["certificate_sha256"], self.leaf.fingerprint(hashes.SHA256()).hex())
        for name in self.meta["names"]:
            with self.subTest(name=name):
                self.assertEqual(handshake(self.folder, name, self.folder / "ca.pem"),
                                 self.leaf.public_bytes(https.serialization.Encoding.DER))

    def test_clients_require_the_right_name_and_per_device_issuer(self):
        other = self.root / "other"
        https.generate(other, "grova-core-001122AABBCD")
        for host, ca in (("wrong.example.test", self.folder), ("10.0.0.5", self.folder), ("192.168.4.1", other)):
            with self.subTest(host=host), self.assertRaises(ssl.SSLCertVerificationError):
                handshake(self.folder, host, ca / "ca.pem")

    def test_source_names_and_lifetimes(self):
        for fields in (dict(board_id="invalid"), dict(days=0), dict(days=31), dict(ips=["0.0.0.0"]),
                       dict(ips=["::1"]), dict(ips=["300.1.1.1"]), dict(dns=["192.168.4.1"]),
                       dict(dns=["*.example.test"]), dict(dns=["-bad"]), dict(dns=["bad\nname"]),
                       dict(dns=["https://localhost"]), dict(dns=["host"] * 7)):
            with self.subTest(fields=fields), self.assertRaises(ValueError):
                https.generate(self.root / "invalid", **{"board_id": BOARD, **fields})
        self.assertFalse((self.root / "invalid").exists())
        with self.assertRaises(ValueError):
            https.private_location(ROOT / "include" / "fixture")
        with self.assertRaises(ValueError):
            https.write_header(self.folder, ROOT / "src" / "test-fixture.h")

    def test_certificate_window_at_build_time(self):
        first, end = self.leaf.not_valid_before_utc, self.leaf.not_valid_after_utc
        for now in (first - timedelta(seconds=1), end, end + timedelta(days=1)):
            with self.assertRaises(ValueError):
                https.credentials(self.folder, when=now)
        self.assertEqual(https.credentials(self.folder, when=first)[0], self.meta)

    def test_missing_corrupt_and_mismatched_files_cannot_build_a_header(self):
        other = self.root / "other"
        https.generate(other, BOARD)
        for name in ("cert.pem", "key.pem", "ca.pem"):
            path = self.folder / name
            original = path.read_bytes()
            path.unlink()
            with self.assertRaises(OSError):
                https.write_header(self.folder, self.header)
            for data in (b"", b"bad", b"x" * 4097, original + original, (other / name).read_bytes()):
                path.write_bytes(data)
                path.chmod(0o600)
                with self.subTest(name=name, length=len(data)), self.assertRaises(ValueError):
                    https.write_header(self.folder, self.header)
            path.write_bytes(original)
        self.assertFalse(self.header.exists())

    def test_header_contents_and_replacement(self):
        https.write_header(self.folder, self.header)
        data = self.header.read_text()
        # A failed assertion must not print a key-bearing header in CI.
        self.assertTrue(f'char Core[] = "{BOARD}"' in data)
        self.assertTrue(f'char CertificateSha256[] = "{self.meta["certificate_sha256"]}"' in data)
        self.assertTrue(json.dumps((self.folder / "cert.pem").read_text()) in data)
        self.assertTrue(json.dumps((self.folder / "key.pem").read_text()) in data)
        self.assertFalse(json.dumps((self.folder / "ca.pem").read_text()) in data)
        modified = self.header.stat().st_mtime_ns
        https.write_header(self.folder, self.header)
        self.assertEqual(self.header.stat().st_mtime_ns, modified)
        replacement = self.root / "replacement"
        new = https.generate(replacement, BOARD)
        https.write_header(replacement, self.header)
        self.assertFalse(self.meta["certificate_sha256"] in self.header.read_text())
        self.assertTrue(new["certificate_sha256"] in self.header.read_text())

    def test_interrupted_header_update_leaves_no_temporary_private_copy(self):
        with patch.object(Path, "replace", side_effect=OSError), self.assertRaises(OSError):
            https.write_header(self.folder, self.header)
        self.assertEqual(list(self.header.parent.iterdir()), [])

    def test_platformio_requires_explicit_credentials_even_on_cached_builds(self):
        generated = self.root / "grova_founder_s3_access" / "grova_generated"
        with patch.dict(os.environ, {"GROVA_HTTPS_DIR": str(self.folder)}):
            https.prepare_access_build(generated)
            (self.folder / "key.pem").unlink()
            with self.assertRaises(FileNotFoundError):
                https.prepare_access_build(generated)
        self.assertTrue((generated / "grova_https.h").is_file())
        with patch.dict(os.environ, {"GROVA_HTTPS_DIR": ""}), self.assertRaises(ValueError):
            https.prepare_access_build(generated)

    @unittest.skipUnless(os.name == "posix", "Windows uses filesystem ACLs")
    def test_local_permissions(self):
        https.write_header(self.folder, self.header)
        key = self.folder / "key.pem"
        for path in (self.folder, key, self.header):
            self.assertEqual(path.stat().st_mode & 0o077, 0)
            path.chmod(path.stat().st_mode | 0o040)
            with self.assertRaises(ValueError):
                https.write_header(self.folder, self.header)
            path.chmod(path.stat().st_mode & ~0o077)

    def test_cli_prints_public_metadata_only_and_will_not_overwrite(self):
        destination = self.root / "cli"
        tool = [sys.executable, https.__file__]
        generate = tool + ["generate", "--board-id", BOARD, "--output", destination,
                           "--ip", "127.0.0.1", "--dns", "localhost"]
        result = subprocess.run(generate, check=True, capture_output=True)
        self.assertEqual(set(json.loads(result.stdout)), set(self.meta))
        self.assertNotIn(b"PRIVATE", result.stdout + result.stderr)
        self.assertEqual({p.name for p in destination.iterdir()}, {"ca.pem", "cert.pem", "key.pem"})
        self.assertEqual(subprocess.run(generate, capture_output=True).returncode, 2)
        self.assertEqual(subprocess.check_output(tool + ["check", destination]), result.stdout)


if __name__ == "__main__":
    unittest.main()

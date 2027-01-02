"""Offline interop and sender state tests using dedicated, temporary MQTT keys."""

from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

from cryptography.hazmat.primitives import serialization
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import paired_mqtt_command as mqtt


BOARD = "grova-core-001122AABBCC"
BOOT = "ab1234567890cdef"
COMMAND = dict(cmd="stop_all", cmd_id="Lüfter", boot_session_id=BOOT, expires_at_s=1900000000)
BODY = json.dumps(COMMAND, ensure_ascii=False).encode("utf-8") + b"\r\n"


class PairedCommandTest(unittest.TestCase):
    def setUp(self):
        self.key = Ed25519PrivateKey.generate()
        self.params = dict(key=self.key, board_id=BOARD, boot_session_id=BOOT,
                           slot=8, counter=0xabcd, body=BODY)

    def signed(self, **params):
        return mqtt.sign_command(**{**self.params, **params})

    def test_exact_context_and_unchanged_utf8(self):
        frame = self.signed()
        signature, message = frame.split(b"\n", 1)
        self.assertRegex(signature, rb"^[0-9a-f]{128}$")
        self.assertEqual(message, f"GROVA-MQTT-V1 {BOARD} {BOOT} 8 0000abcd\n".encode() + BODY)
        self.key.public_key().verify(bytes.fromhex(signature.decode("ascii")), message)
        self.assertEqual(mqtt.public_hex(self.key), mqtt.public_hex(self.key.public_key()))

    def test_sender_command_names_match_firmware_transport_policy(self):
        policy = (ROOT / "src/controller/access_policy.h").read_text()
        names = re.findall(r'\{"(\w+)",\s*Command::\w+,\s*Role::\w+,\s*true\}', policy)
        self.assertCountEqual(names, mqtt.MQTT_COMMANDS)

    def test_frame_includes_header_and_signature_in_byte_limit(self):
        full = BODY + b" " * (4096 - len(self.signed()))
        self.assertEqual(len(self.signed(body=full)), 4096)
        with self.assertRaises(ValueError):
            self.signed(body=full + b" ")

    def test_require_context_and_unsigned_nonzero_counter(self):
        for name, invalid in (("slot", [True, 0, 9]), ("counter", [False, 0, -1, 2**32, 1.0]),
                              ("board_id", ["grova-core-012", BOARD + "\n"]),
                              ("boot_session_id", [BOOT.upper(), "a"*16, BOOT[:-1]]),
                              ("key", [self.key.public_key(), b"invalid"])):
            for value in invalid:
                with self.subTest(field=name), self.assertRaises(ValueError):
                    self.signed(**{name: value})
        self.assertIn(b" 1 ffffffff\n", self.signed(slot=1, counter=2**32 - 1))

    def test_required_fields_and_utf8_identity_limit(self):
        for field in COMMAND:
            with self.subTest(field=field), self.assertRaises(ValueError):
                self.signed(body=json.dumps({k: v for k, v in COMMAND.items() if k != field}).encode())
        for field, values in (("cmd", [None, "test_output", "does_not_exist", []]),
                              ("cmd_id", [None, " ", "a\x7f", "b\n", "ü"*24]),
                              ("expires_at_s", [None, True, 1.0, 0, -1, 2**32])):
            for value in values:
                with self.subTest(field=field, value=value), self.assertRaises(ValueError):
                    self.signed(body=json.dumps({**COMMAND, field: value}).encode())
        self.signed(body=json.dumps(dict(COMMAND, cmd_id="ü"*23 + "a", expires_at_s=2**32 - 1)).encode())

    def test_invalid_and_ambiguous_json_rejected(self):
        prefix = BODY.rstrip()[:-1]
        for extra in (b'"cmd":"stop_all"', b'"q":{"x":1,"x":1}', b'"x":NaN', b'"x":1e999',
                      rb'"x":"\ud800"', rb'"x":"\u0000"', b'"x":"\xff"', b'"x":'+b'['*10+b']'*10):
            with self.subTest(extra=extra), self.assertRaises(ValueError):
                self.signed(body=prefix + b"," + extra + b"}")
        for raw in (b"[]", b"{}{}", BODY + b"unreviewed", BODY + b"\0"):
            with self.assertRaises(ValueError):
                self.signed(body=raw)

    def test_shared_counter_reservation_is_atomic_and_scoped(self):
        with tempfile.TemporaryDirectory() as folder:
            state = Path(folder) / "state"
            def reserve(number):
                try:
                    mqtt.reserve_counter(state, BOARD, BOOT, 1, number)
                    return True
                except ValueError:
                    return False
            with ThreadPoolExecutor(max_workers=3) as pool:
                self.assertEqual(sum(pool.map(reserve, [8, 8, 8])), 1)
            self.assertFalse(reserve(7))
            self.assertTrue(reserve(10))
            mqtt.reserve_counter(state, BOARD, "ab"*8, 1, 1)
            mqtt.reserve_counter(state, BOARD, BOOT, 2, 1)
            mqtt.reserve_counter(state, "grova-core-112233445566", BOOT, 1, 1)

    def test_offline_cli_publishes_only_fresh_files_and_counters(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            key, pub, body, output = (root / name for name in ("mqtt", "mqtt.pub", "body", "frame"))
            key.write_bytes(self.key.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.OpenSSH,
                                                   serialization.NoEncryption()))
            pub.write_bytes(self.key.public_key().public_bytes(serialization.Encoding.OpenSSH,
                                                               serialization.PublicFormat.OpenSSH) + b" pairing\n")
            body.write_bytes(BODY)
            cli = [sys.executable, mqtt.__file__]
            self.assertEqual(subprocess.check_output([*cli, "public", "--key", pub]).decode().strip(),
                             mqtt.public_hex(self.key))
            command = [*cli, "sign", body, "--key", key, "--board-id", BOARD, "--boot-session-id", BOOT,
                       "--slot", "8", "--counter", "43981", "--output"]
            result = subprocess.run(command + [output], capture_output=True, check=True)
            self.assertFalse(result.stdout)
            self.assertEqual(output.read_bytes(), self.signed())
            for path in (output, root / "second"):
                result = subprocess.run(command + [path], capture_output=True)
                self.assertEqual(result.returncode, 2)
                self.assertNotIn(b"Traceback", result.stderr)
            self.assertFalse((root / "second").exists())
            self.assertEqual(output.read_bytes(), self.signed())

    def test_encrypted_explicit_key_with_passphrase_prompt(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            key, body, output = root / "private", root / "body", root / "frame"
            key.write_bytes(self.key.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.OpenSSH,
                                                   serialization.BestAvailableEncryption(b"disposable-test-only")))
            body.write_bytes(BODY)
            args = ["mqtt", "sign", str(body), "--key", str(key), "--ask-passphrase", "--board-id", BOARD,
                    "--boot-session-id", BOOT, "--slot", "8", "--counter", "43981", "--output", str(output)]
            with patch.object(sys, "argv", args), patch.object(mqtt, "getpass", return_value="disposable-test-only"):
                mqtt.main()
            self.assertEqual(output.read_bytes(), self.signed())


if __name__ == "__main__":
    unittest.main()

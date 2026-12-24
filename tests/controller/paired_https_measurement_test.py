"""Simulate local HTTPS memory replies. The native integration uses real TLS on loopback."""

from copy import deepcopy
import hashlib
import io
import json
from pathlib import Path
import sys
import unittest
from unittest.mock import MagicMock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import measure_paired_https as probe


BOARD = "grova-core-001122AABBCC"
FINGERPRINT = hashlib.sha256(b"fixture").hexdigest()
PASSWORD = "cd" * 16


def observation(active, established, peak, stack):
    region = dict(free_bytes=54000, largest_block_bytes=30000, free_blocks=20)
    return dict(version=1, internal_8bit=region, psram_8bit=region,
                https=dict(cube_id=BOARD, boot_session_id="ab"*8, failed=2, setup_errors=0, timeouts=1,
                           active=active, established=established, max_active=peak, min_worker_stack_bytes=stack,
                           max_handshake_ms=700))


class Measurement(unittest.TestCase):
    def setUp(self):
        self.documents = [observation(1, 7, 1, 3000), observation(2, 9, 2, 2200),
                          observation(1, 9, 2, 2200), observation(1, 10, 2, 2200)]
        self.clients = [MagicMock() for _ in self.documents]
        self.responses = []
        # The second connection stays open while the third request completes.
        for client, document in zip([self.clients[i] for i in (0, 2, 1, 3)], self.documents):
            client.sock.getpeercert.side_effect = lambda binary_form=False: (
                b"fixture" if binary_form else {"subject": ((("commonName", BOARD),),)})
            response = client.getresponse.return_value.__enter__.return_value
            response.status = 200
            self.responses.append(response)
            response.getheader.side_effect = lambda key, default=None, d=document: (
                str(len(json.dumps(d))) if key == "Content-Length" else default)
            response.read.side_effect = lambda length, d=document: json.dumps(d).encode()[:length]

    def run_measurement(self, **changes):
        options = dict(host="192.168.4.1", board_id=BOARD, ca="ca.pem", fingerprint=FINGERPRINT,
                       user="grova1", password=PASSWORD)
        with patch.object(probe.ssl, "create_default_context") as context, \
                patch.object(probe.http.client, "HTTPSConnection", side_effect=self.clients):
            result = probe.measure(**{**options, **changes})
            context.assert_called_once_with(cafile="ca.pem")
            return result

    def test_isolated_window_checks_each_peer_and_only_exports_metrics(self):
        self.documents[2]["extra"] = "excluded"
        self.documents[1]["https"]["extra"] = "excluded"
        result = self.run_measurement()
        self.assertEqual(result["physical_acceptance"], "OPEN")
        self.assertEqual(result["samples"]["concurrent"]["active"], 2)
        for client in self.clients:
            client.connect.assert_called_once()
            client.close.assert_called_once()
            self.assertFalse(client.auto_open)
            self.assertEqual(client.request.call_args.args, ("GET", "/api/v1/diagnostics/memory"))
            header = client.request.call_args.kwargs["headers"]["Authorization"]
            self.assertNotIn(header, json.dumps(result))
        for value in ("excluded", PASSWORD, "grova1", "192.168.4.1"):
            self.assertNotIn(value, json.dumps(result))

    def test_check_new_leaf_before_sending_credentials(self):
        self.clients[2].sock.getpeercert.side_effect = lambda binary_form=False: (
            b"other" if binary_form else {"subject": ((("commonName", BOARD),),)})
        with self.assertRaisesRegex(ValueError, "fingerprint"):
            self.run_measurement()
        self.clients[2].request.assert_not_called()
        for client in self.clients[:3]:
            client.close.assert_called_once()

    def test_wrong_board_name_stops_before_request(self):
        with self.assertRaisesRegex(ValueError, "board identity"):
            self.run_measurement(board_id="grova-core-112233445566")
        self.clients[0].request.assert_not_called()

    def test_missing_board_name_stops_before_request(self):
        self.clients[0].sock.getpeercert.side_effect = lambda binary_form=False: b"fixture" if binary_form else {}
        with self.assertRaisesRegex(ValueError, "board identity"):
            self.run_measurement()
        self.clients[0].request.assert_not_called()

    def test_invalid_inputs_never_connect(self):
        for change in (dict(host="controller.local"), dict(host="0.0.0.0"), dict(host="224.0.0.1"),
                       dict(user="grova0"), dict(password="short"), dict(fingerprint="ab"*31)):
            with self.subTest(change=change), self.assertRaises(ValueError):
                self.run_measurement(**change)
        self.clients[0].connect.assert_not_called()

    def test_denial_or_redirect_never_retried(self):
        for status in (301, 401, 403, 503):
            self.responses[0].status = status
            with self.subTest(status=status), self.assertRaisesRegex(ValueError, str(status)):
                self.run_measurement()
        self.clients[1].connect.assert_not_called()
        self.responses[0].read.assert_not_called()

    def test_historical_peak_and_unrelated_traffic_cannot_prove_concurrency(self):
        for i, change in [(1, dict(active=1)), (2, dict(active=2)), (1, dict(max_active=1)),
                          (2, dict(established=10)), (3, dict(max_active=1)), (2, dict(boot_session_id="cd"*8)),
                          (3, dict(max_handshake_ms=680)), (3, dict(min_worker_stack_bytes=2300)),
                          (1, dict(failed=3)), (3, dict(timeouts=2)), (2, dict(setup_errors=1)),
                          (1, dict(established=2**32-1)), (3, dict(active=True)), (3, dict(min_worker_stack_bytes=False)),
                          (1, dict(cube_id="grova-core-000000000000")), (3, dict(min_worker_stack_bytes=None))]:
            original = deepcopy(self.documents[i])
            self.documents[i]["https"].update(change)
            with self.subTest(change=change), self.assertRaises(ValueError):
                self.run_measurement()
            self.documents[i].update(original)

    def test_bad_framing_and_duplicate_fields(self):
        for field, value in (("Content-Length", "1025"), ("Content-Length", "0"),
                             ("Transfer-Encoding", "chunked"), ("Content-Encoding", "gzip")):
            headers = {"Content-Length": "256", field: value}
            self.responses[0].getheader.side_effect = headers.get
            with self.subTest(field=field), self.assertRaises(ValueError):
                self.run_measurement()
        self.responses[0].read.assert_not_called()
        raw = b'{"version":1,"version":1}'
        self.responses[0].getheader.side_effect = {"Content-Length": str(len(raw))}.get
        self.responses[0].read.side_effect = io.BytesIO(raw).read
        with self.assertRaisesRegex(ValueError, "Duplicate"):
            self.run_measurement()

    def test_missing_memory_region_or_impossible_free_space(self):
        del self.documents[0]["psram_8bit"]
        with self.assertRaisesRegex(ValueError, "region"):
            self.run_measurement()
        self.documents[0]["internal_8bit"]["largest_block_bytes"] = 60000
        with self.assertRaisesRegex(ValueError, "block"):
            self.run_measurement()


if __name__ == "__main__":
    unittest.main()

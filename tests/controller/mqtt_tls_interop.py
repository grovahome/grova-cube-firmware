"""Run the Founder TLS backend against a local TLS server with disposable certificates."""

from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import socket
import ssl
import subprocess
import tempfile
import time
import unittest


ROOT = Path(__file__).resolve().parents[2]


class BrokerTlsInterop(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.directory = Path(temporary.name)
        self.peer = self.directory / "peer"
        subprocess.run(["g++", "-std=c++17", "-Itests/controller/tls_host", "-Itests/host/include", "-Isrc",
                        "tests/controller/tls_host/peer.cpp", "src/controller/mqtt_tls.cpp",
                        "-lmbedtls", "-lmbedx509", "-lmbedcrypto", "-o", str(self.peer)], cwd=ROOT, check=True)
        for ca in ("root", "foreign"):
            self.openssl("req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "14", "-subj", "/CN=" + ca,
                         "-keyout", ca + ".key", "-out", ca + ".pem", "-addext", "basicConstraints=critical,CA:TRUE",
                         "-addext", "keyUsage=critical,keyCertSign,cRLSign")
        (self.directory / "extensions").write_text(
            "basicConstraints=critical,CA:FALSE\nextendedKeyUsage=serverAuth\nsubjectAltName=DNS:broker.test\n")
        self.issue_leaf(3)

    def openssl(self, *args):
        subprocess.run(["openssl", *args], cwd=self.directory, stdout=subprocess.DEVNULL,
                       stderr=subprocess.PIPE, check=True)

    def issue_leaf(self, days):
        self.openssl("req", "-new", "-newkey", "rsa:2048", "-nodes", "-subj", "/CN=broker.test",
                     "-out", "leaf.csr", "-keyout", "leaf.key")
        self.openssl("x509", "-req", "-in", "leaf.csr", "-CA", "root.pem", "-CAkey", "root.key",
                     "-CAcreateserial", "-days", str(days), "-extfile", "extensions", "-out", "leaf.pem")

    def verify_connection(self, reason=None, ca="root.pem", host="broker.test", epoch=None):
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.load_cert_chain(self.directory / "leaf.pem", self.directory / "leaf.key")
        def echo(listener):
            sock, _ = listener.accept()
            with sock:
                sock.settimeout(5)
                try:
                    with context.wrap_socket(sock, server_side=True) as stream:
                        while data := stream.recv(16384):
                            stream.sendall(data)
                except (ssl.SSLError, ConnectionResetError):
                    if reason is None:
                        raise
        with socket.socket() as listener, ThreadPoolExecutor(max_workers=1) as pool:
            listener.bind(("127.0.0.1", 0))
            listener.settimeout(5)
            listener.listen(1)
            done = pool.submit(echo, listener)
            result = subprocess.run([str(self.peer), ca, host, str(listener.getsockname()[1]),
                                     str(int(time.time()) if epoch is None else epoch)], cwd=self.directory, timeout=8,
                                    text=True, stdout=subprocess.PIPE)
            self.assertEqual(result.returncode, 3 if reason else 0)
            self.assertEqual(result.stdout.strip(), reason or "")
            done.result(timeout=6)

    def test_trust_identity_dates_and_rotation(self):
        self.verify_connection()
        now = int(time.time())
        for reason, options in (("CERTIFICATE_TRUST", {"ca": "foreign.pem"}),
                                ("HOSTNAME_MISMATCH", {"host": "wrong.test"}), ("SETUP", {"epoch": 0}),
                                ("CERTIFICATE_NOT_YET_VALID", {"epoch": now - 86400}),
                                ("CERTIFICATE_EXPIRED", {"epoch": now + 4 * 86400})):
            with self.subTest(options=options):
                self.verify_connection(reason, **options)
        self.issue_leaf(30)
        self.verify_connection()
        self.verify_connection("CERTIFICATE_EXPIRED", epoch=now + 15 * 86400)  # Only the CA has expired.
        for name in ("leaf.pem", "root.key"):
            result = subprocess.run([str(self.peer), name, "broker.test", "0", str(now)], cwd=self.directory)
            self.assertEqual(result.returncode, 2)

    def test_silent_broker_releases_the_worker(self):
        with socket.socket() as listener:
            listener.bind(("127.0.0.1", 0))
            listener.listen(1)
            started = time.monotonic()
            result = subprocess.run([str(self.peer), "root.pem", "broker.test",
                                     str(listener.getsockname()[1]), str(int(time.time()))],
                                    cwd=self.directory, timeout=6, text=True, stdout=subprocess.PIPE)
            self.assertEqual(result.returncode, 3)
            self.assertEqual(result.stdout.strip(), "TIMEOUT")
            self.assertGreaterEqual(time.monotonic() - started, 2.9)


if __name__ == "__main__":
    unittest.main()

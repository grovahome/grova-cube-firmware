"""Issue and check short-lived HTTPS credentials for one isolated Founder Core."""

import argparse
from datetime import datetime, timedelta, timezone
from ipaddress import IPv4Address
import json
import os
from pathlib import Path
import re
import stat
from tempfile import NamedTemporaryFile

from cryptography import x509
from cryptography.exceptions import InvalidSignature, UnsupportedAlgorithm
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.x509.oid import ExtendedKeyUsageOID, NameOID
from cryptography.x509.verification import PolicyBuilder, Store, VerificationError


ROOT = Path(__file__).resolve().parents[1]
AP = "192.168.4.1"
MAX_DAYS = 30
SKEW = timedelta(minutes=5)
PEM = serialization.Encoding.PEM


def private_location(path, *, build=False):
    """Keep local keys and key-bearing headers out of source directories."""
    location = path.resolve()
    if location.is_relative_to(ROOT) and not location.is_relative_to(ROOT / ".cache"):
        if not (build and location.is_relative_to(ROOT / ".pio")):
            raise ValueError("Keep HTTPS keys outside the repository or in the ignored .cache directory")


def require_private(path):
    if os.name == "posix":
        info = path.stat()
        if info.st_uid != os.getuid() or info.st_mode & 0o077:
            raise ValueError(f"{path.name} must be accessible only to its owner")


def server_names(board_id, ips, dns):
    if not re.fullmatch(r"grova-core-[0-9A-F]{12}", board_id):
        raise ValueError("Use the exact cube_id from USB status with 12 uppercase hex digits")
    names = [x509.DNSName(board_id.lower() + ".local"), x509.IPAddress(IPv4Address(AP))]
    for value in ips:
        ip = IPv4Address(value)
        if ip.is_unspecified or ip.is_multicast or ip.is_reserved:
            raise ValueError("Specify a unicast IPv4 address")
        names.append(x509.IPAddress(ip))
    for value in dns:
        host = value.lower()
        if (len(host) > 253 or not re.search("[a-z]", host)
                or not all(re.fullmatch(r"[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?", label)
                           for label in host.split("."))):
            raise ValueError("Specify one ASCII DNS name without a wildcard, scheme or port")
        names.append(x509.DNSName(host))
    if len(names) > 8:
        raise ValueError("Use at most six additional addresses or names")
    return list(dict.fromkeys(names))


def usage(ca):
    return x509.KeyUsage(digital_signature=not ca, content_commitment=False, key_encipherment=False,
                         data_encipherment=False, key_agreement=False, key_cert_sign=ca, crl_sign=ca,
                         encipher_only=False, decipher_only=False)


def subject(text):
    return x509.Name([x509.NameAttribute(NameOID.COMMON_NAME, text)])


def key_bytes(key):
    return key.private_bytes(PEM, serialization.PrivateFormat.TraditionalOpenSSL, serialization.NoEncryption())


def generate(directory, board_id, ips=(), dns=(), days=7):
    """Create one disposable issuer per device. Its signing key never goes to disk."""
    if type(days) is not int or not 1 <= days <= MAX_DAYS:
        raise ValueError(f"Specify a lifetime of 1 to {MAX_DAYS} days")
    names = server_names(board_id, ips, dns)
    private_location(directory)
    now = datetime.now(timezone.utc)
    issuer = ec.generate_private_key(ec.SECP256R1())
    device = ec.generate_private_key(ec.SECP256R1())
    issuer_name = subject("GROVA lab " + board_id)
    base = (x509.CertificateBuilder().issuer_name(issuer_name).not_valid_before(now - SKEW)
            .not_valid_after(now + timedelta(days=days)))
    ca = (base.subject_name(issuer_name).public_key(issuer.public_key()).serial_number(x509.random_serial_number())
          .add_extension(x509.BasicConstraints(ca=True, path_length=0), critical=True)
          .add_extension(usage(True), critical=True)
          .add_extension(x509.SubjectKeyIdentifier.from_public_key(issuer.public_key()), critical=False)
          .sign(issuer, hashes.SHA256()))
    leaf = (base.subject_name(subject(board_id)).public_key(device.public_key()).serial_number(x509.random_serial_number())
            .add_extension(x509.BasicConstraints(ca=False, path_length=None), critical=True)
            .add_extension(usage(False), critical=True)
            .add_extension(x509.ExtendedKeyUsage([ExtendedKeyUsageOID.SERVER_AUTH]), critical=False)
            .add_extension(x509.AuthorityKeyIdentifier.from_issuer_public_key(issuer.public_key()), critical=False)
            .add_extension(x509.SubjectAlternativeName(names), critical=False)
            .sign(issuer, hashes.SHA256()))
    directory.mkdir(mode=0o700)
    for name, data in [("ca.pem", ca.public_bytes(PEM)), ("cert.pem", leaf.public_bytes(PEM)),
                       ("key.pem", key_bytes(device))]:
        with (directory / name).open("xb") as stream:
            if hasattr(os, "fchmod"):
                os.fchmod(stream.fileno(), 0o600)
            stream.write(data)
    return credentials(directory)[0]


def read_pem(path):
    if not stat.S_ISREG(path.lstat().st_mode):
        raise ValueError(f"Expected a regular {path.name} file")
    if path.name == "key.pem":
        require_private(path)
    with path.open("rb") as stream:
        data = stream.read(4097)
    if not 0 < len(data) <= 4096:
        raise ValueError(f"Unexpected {path.name} length")
    return data.replace(b"\r\n", b"\n")


def credentials(directory, when=None):
    """Accept only the per-board ECDSA profile, then verify the TLS chain and names."""
    private_location(directory)
    require_private(directory)
    now = when or datetime.now(timezone.utc)
    try:
        certificates = []
        for name in ("ca.pem", "cert.pem"):
            data = read_pem(directory / name)
            cert = x509.load_pem_x509_certificate(data)
            if (cert.public_bytes(PEM) != data or not isinstance(cert.public_key(), ec.EllipticCurvePublicKey)
                    or not isinstance(cert.public_key().curve, ec.SECP256R1)
                    or not isinstance(cert.signature_hash_algorithm, hashes.SHA256)):
                raise ValueError("Expected one ECDSA P-256 certificate per file")
            if (not cert.not_valid_before_utc <= now < cert.not_valid_after_utc
                    or cert.not_valid_after_utc - cert.not_valid_before_utc > timedelta(days=MAX_DAYS) + SKEW):
                raise ValueError("Certificate is outside its permitted validity window")
            certificates.append(cert)
        ca, leaf = certificates
        secret = read_pem(directory / "key.pem")
        key = serialization.load_pem_private_key(secret, password=None)
        if (not isinstance(key, ec.EllipticCurvePrivateKey) or key.public_key() != leaf.public_key()
                or key.public_key() == ca.public_key() or key_bytes(key) != secret):
            raise ValueError("Require one matching device key, separate from the issuer")
        ids = leaf.subject.get_attributes_for_oid(NameOID.COMMON_NAME)
        if len(ids) != 1:
            raise ValueError("Missing or ambiguous board ID")
        board_id = ids[0].value
        if ca.subject != subject("GROVA lab " + board_id) or leaf.subject != subject(board_id):
            raise ValueError("Wrong per-board issuer or subject")
        ca.verify_directly_issued_by(ca)
        for cert, is_ca in ((ca, True), (leaf, False)):
            constraints = cert.extensions.get_extension_for_class(x509.BasicConstraints)
            capabilities = cert.extensions.get_extension_for_class(x509.KeyUsage)
            if (not constraints.critical or constraints.value != x509.BasicConstraints(is_ca, 0 if is_ca else None)
                    or not capabilities.critical or capabilities.value != usage(is_ca)):
                raise ValueError("Unexpected certificate role")
        if list(leaf.extensions.get_extension_for_class(x509.ExtendedKeyUsage).value) != [ExtendedKeyUsageOID.SERVER_AUTH]:
            raise ValueError("Expected a dedicated server certificate")
        names = list(leaf.extensions.get_extension_for_class(x509.SubjectAlternativeName).value)
        addresses = [str(n.value) for n in names if isinstance(n, x509.IPAddress) and str(n.value) != AP]
        hosts = [n.value for n in names if isinstance(n, x509.DNSName) and n.value != board_id.lower() + ".local"]
        expected = server_names(board_id, addresses, hosts)
        if len(names) != len(expected) or set(names) != set(expected):
            raise ValueError("Require the setup IP and board DNS name with no duplicate or unsupported entries")
        policy = PolicyBuilder().store(Store([ca])).time(now).max_chain_depth(0)
        for name in expected:
            policy.build_server_verifier(name).verify(leaf, [])
    except (InvalidSignature, UnsupportedAlgorithm, TypeError, VerificationError, x509.ExtensionNotFound,
            x509.DuplicateExtension, x509.UnsupportedGeneralNameType) as error:
        raise ValueError("Invalid Founder HTTPS identity, issuer or key") from error
    metadata = dict(cube_id=board_id, names=[str(n.value) for n in expected],
                    expires=leaf.not_valid_after_utc.isoformat(), ca_sha256=ca.fingerprint(hashes.SHA256()).hex(),
                    certificate_sha256=leaf.fingerprint(hashes.SHA256()).hex())
    return metadata, leaf.public_bytes(PEM), secret


def write_header(directory, header):
    private_location(header, build=True)
    metadata, cert, key = credentials(directory)
    fields = {"Core": metadata["cube_id"], "Certificate": cert.decode("ascii"),
              "PrivateKey": key.decode("ascii"), "CertificateSha256": metadata["certificate_sha256"]}
    text = "#pragma once\nnamespace founderHttps {\n"
    text += "".join(f"static constexpr char {name}[] = {json.dumps(value)};\n" for name, value in fields.items())
    data = (text + "}  // namespace founderHttps\n").encode("ascii")
    header.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
    if header.is_symlink():
        raise ValueError("Refusing to overwrite a linked HTTPS header")
    if header.exists() and header.read_bytes() == data:
        require_private(header)
        return metadata
    stream = NamedTemporaryFile(dir=header.parent, delete=False)
    temporary = Path(stream.name)
    try:
        with stream:
            stream.write(data)
        temporary.replace(header)
    finally:
        temporary.unlink(missing_ok=True)
    return metadata


def prepare_access_build(destination):
    directory = os.environ.get("GROVA_HTTPS_DIR")
    if not directory:
        raise ValueError("Paired build requires GROVA_HTTPS_DIR. See docs/founder-https.md")
    # Firmware, objects and ELF all contain the private leaf key.
    target = destination.parent
    private_location(target, build=True)
    if target.name != "grova_founder_s3_access" or target.is_symlink() or destination.is_symlink():
        raise ValueError("Require a dedicated paired build directory")
    target.mkdir(mode=0o700, parents=True, exist_ok=True)
    if os.name == "posix":
        target.chmod(0o700)
    write_header(Path(directory), destination / "grova_https.h")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="action", required=True)
    issue = commands.add_parser("generate", help="Create one disposable lab identity in a new private directory")
    issue.add_argument("--board-id", required=True)
    issue.add_argument("--output", type=Path, required=True)
    issue.add_argument("--ip", action="append", default=[], help="Additional IPv4 address (repeatable)")
    issue.add_argument("--dns", action="append", default=[], help="Additional DNS name (repeatable)")
    issue.add_argument("--days", type=int, default=7)
    check = commands.add_parser("check", help="Check all three files and print public fingerprints")
    check.add_argument("directory", type=Path)
    args = parser.parse_args()
    try:
        result = (generate(args.output, args.board_id, args.ip, args.dns, args.days)
                  if args.action == "generate" else credentials(args.directory)[0])
    except (OSError, ValueError) as error:
        parser.exit(2, f"{error}\n")
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()

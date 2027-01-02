import copy
import hashlib
import io
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from jsonschema import ValidationError

from profile_contract_cases import HOST_FIRMWARE_VERSION, profile_cases

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from validate_profiles import (CATALOG_METADATA, MAX_PROFILE_BYTES, ROOT, compare_profiles, load_profile,
                               main, profile_validator, validate_catalog, validate_profile)


class ProfileFormatTest(unittest.TestCase):
    def setUp(self):
        self.profile = load_profile(ROOT / "profiles/examples/temperature-ventilation.json")
        self.validator = profile_validator()

    def validate(self):
        validate_profile(self.profile, self.validator)

    def test_provided_example(self):
        self.validate()

    def test_validator_errors_keep_private_input_out_of_console_output(self):
        marker = "private_network"
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            profiles = root / "profiles"
            profiles.mkdir()
            (profiles / "schema.json").write_bytes((ROOT / "profiles/schema.json").read_bytes())
            (profiles / "catalog.json").write_text('{"%s":0,"%s":1}' % (marker, marker))
            candidate = root / f"{marker}.json"
            base = ROOT / "profiles/examples/temperature-ventilation.json"
            invalid = copy.deepcopy(self.profile)
            invalid["automation"]["exhaust_fan"]["rules"][0]["sensor_role"] = marker
            cases = [
                ([str(candidate)], {**self.profile, "schema_version": marker}, "Schema check failed"),
                (["--compare", str(base), str(candidate)], invalid, "Invalid profile"),
                (["--catalog"], {}, "Invalid profile or catalog"),
            ]
            for args, payload, expected in cases:
                with self.subTest(args=args):
                    candidate.write_text(json.dumps(payload), encoding="utf-8")
                    with (patch("validate_profiles.ROOT", root), patch.object(sys, "argv", ["validate", *args]),
                          patch("sys.stdout", new_callable=io.StringIO) as stdout,
                          patch("sys.stderr", new_callable=io.StringIO) as stderr):
                        self.assertEqual(main(), 1)
                        self.assertIn(expected, stderr.getvalue())
                        self.assertNotIn(marker, stdout.getvalue() + stderr.getvalue())

    def test_compare_revisions_reports_semantic_changes_without_profile_values(self):
        changed = copy.deepcopy(self.profile)
        changed["version"] = "0.2.0"
        changed["description"] = "Private installation note."
        changed["sensor_roles"]["ambient"] = {
            "label": "Ambient", "quantity": "climate.humidity_pct", "required": False,
        }
        changed["automation"]["exhaust_fan"]["rules"][0]["target"] += 1
        with tempfile.TemporaryDirectory() as directory:
            candidate = Path(directory) / "candidate.json"
            base = ROOT / "profiles/examples/temperature-ventilation.json"
            candidate.write_text(json.dumps(changed), encoding="utf-8")
            result = subprocess.run([sys.executable, str(ROOT / "tools/validate_profiles.py"),
                                     "--compare", str(base), str(candidate)],
                                    capture_output=True, text=True, check=True)
        report = json.loads(result.stdout)
        self.assertEqual(report["candidate_version"], "0.2.0")
        self.assertEqual(report["changed_fields"], ["description"])
        self.assertEqual(report["roles"]["sensor_roles"],
                         {"added": ["ambient"], "removed": [], "changed": []})
        self.assertEqual(report["roles"]["automation"]["changed"], ["exhaust_fan"])
        self.assertNotIn(changed["description"], result.stdout)
        self.assertEqual(compare_profiles(changed, self.profile, self.validator)
                         ["roles"]["sensor_roles"]["removed"], ["ambient"])

    def test_compare_revisions_rejects_incompatible_or_invalid_profiles(self):
        changed = copy.deepcopy(self.profile)
        changed["id"] = "another-profile"
        with self.assertRaisesRegex(ValueError, "same ID"):
            compare_profiles(self.profile, changed, self.validator)
        changed["script"] = "custom"
        with self.assertRaises(ValidationError):
            compare_profiles(self.profile, changed, self.validator)

    def test_reject_executable_and_deployment_fields(self):
        for field in ("script", "gpio", "wifi_password"):
            with self.subTest(field=field):
                candidate = copy.deepcopy(self.profile)
                candidate[field] = "untrusted"
                with self.assertRaises(ValidationError):
                    validate_profile(candidate, self.validator)

    def test_reject_missing_roles_and_unknown_schema(self):
        self.profile["automation"]["exhaust_fan"]["rules"][0]["sensor_role"] = "unknown"
        with self.assertRaisesRegex(ValueError, "unknown sensor role"):
            self.validate()
        self.profile["schema_version"] = 2
        with self.assertRaises(ValidationError):
            self.validate()

    def test_timed_pulse_requires_protection(self):
        self.profile["device_roles"]["exhaust_fan"]["capability"] = "timed_pulse"
        with self.assertRaisesRegex(ValueError, "duration, cooldown and zero fallback"):
            self.validate()
        self.profile["automation"]["exhaust_fan"].update(pulse_ms=500, cooldown_s=60)
        self.validate()

    def test_profile_identifiers_reject_trailing_newlines(self):
        for field in ("id", "version"):
            with self.subTest(field=field):
                candidate = copy.deepcopy(self.profile)
                candidate[field] += "\n"
                with self.assertRaises(ValidationError):
                    validate_profile(candidate, self.validator)
        for field in ("sensor_roles", "device_roles", "automation"):
            with self.subTest(field=field):
                candidate = copy.deepcopy(self.profile)
                entries = candidate[field]
                name = next(iter(entries))
                entries[name + "\n"] = entries.pop(name)
                with self.assertRaises(ValidationError):
                    validate_profile(candidate, self.validator)

    def test_integer_fields_accept_integral_numbers_only(self):
        fan = self.profile["automation"]["exhaust_fan"]
        self.profile["schema_version"] = 1.0
        fan["fallback_percent"] = 10.0
        fan["rules"][0]["delay_s"] = 2.0
        self.validate()
        for invalid in (2.5, False, "2"):
            with self.subTest(delay=invalid):
                fan["rules"][0]["delay_s"] = invalid
                with self.assertRaises(ValidationError):
                    self.validate()

    def test_reject_oversized_duplicate_and_non_finite_input(self):
        with tempfile.TemporaryDirectory() as tmp:
            sample = Path(tmp) / "profile.json"
            for text in (" " * (MAX_PROFILE_BYTES + 1), '{"a":1,"a":2}', '{"a":1e309}', '{"a":NaN}'):
                with self.subTest(text=text[:32]):
                    sample.write_text(text, encoding="utf-8")
                    with self.assertRaises(ValueError):
                        load_profile(sample)

    def test_require_valid_json_escapes_and_paired_surrogates(self):
        with tempfile.TemporaryDirectory() as tmp:
            sample = Path(tmp) / "profile.json"
            for text in (r'{"value":"\uD800"}', r'{"value":"\uDC00"}',
                         r'{"\uD800":"value"}', r'{"value":"\uD800\u0041"}',
                         r"""{"value":"\'"}"""):
                with self.subTest(text=text):
                    sample.write_text(text, encoding="utf-8")
                    with self.assertRaises(ValueError):
                        load_profile(sample)
            sample.write_text(r'{"value":"\uD83C\uDF31"}', encoding="utf-8")
            self.assertEqual(load_profile(sample), {"value": "\U0001f331"})


class ProfileCatalogTest(unittest.TestCase):
    def setUp(self):
        workspace = tempfile.TemporaryDirectory()
        self.addCleanup(workspace.cleanup)
        self.directory = Path(workspace.name)
        self.index = self.directory / "catalog.json"
        self.validator = profile_validator()
        self.profile = load_profile(ROOT / "profiles/examples/temperature-ventilation.json")
        self.entry = self.write_profile("examples/temperature-ventilation.json", self.profile)

    def write_profile(self, relative, profile):
        file = self.directory / relative
        file.parent.mkdir(exist_ok=True)
        raw = json.dumps(profile).encode("utf-8")
        file.write_bytes(raw)
        return {**{key: profile.get(key, "") for key in CATALOG_METADATA},
                "path": relative, "sha256": hashlib.sha256(raw).hexdigest()}

    def write_catalog(self, *entries):
        self.index.write_text(json.dumps({
            "format": "grova-profile-catalog", "schema_version": 1, "profiles": entries,
        }), encoding="utf-8")

    def test_checked_in_catalog_and_reviewed_library_package(self):
        self.assertGreater(validate_catalog(ROOT / "profiles/catalog.json", self.validator), 0)
        later = {**self.profile, "version": "0.2.0", "category": "ventilation"}
        entry = self.write_profile("library/temperature-ventilation-0.2.0.json", later)
        self.write_catalog(self.entry, entry)
        self.assertEqual(validate_catalog(self.index, self.validator), 2)

    def test_catalog_rejects_bad_paths_digests_and_metadata(self):
        for changes, message in (
            ({"path": "../temperature-ventilation.json"}, "Unknown catalog profile path"),
            ({"sha256": "f" * 64}, "SHA-256 mismatch"),
            ({"sha256": "not-a-hash"}, "SHA-256 mismatch"),
            ({"category": "mislabeled"}, "Catalog metadata mismatch"),
        ):
            with self.subTest(changes=changes):
                self.write_catalog({**self.entry, **changes})
                with self.assertRaisesRegex(ValueError, message):
                    validate_catalog(self.index, self.validator)
        self.write_catalog(self.entry)
        (self.directory / self.entry["path"]).write_bytes(b"{}")
        with self.assertRaisesRegex(ValueError, "SHA-256 mismatch"):
            validate_catalog(self.index, self.validator)

    def test_catalog_revalidates_profile_schema_with_matching_digest(self):
        for field in ("license", "sensor_roles"):
            with self.subTest(field=field):
                profile = self.profile.copy()
                del profile[field]
                self.write_catalog(self.write_profile(self.entry["path"], profile))
                with self.assertRaisesRegex(ValidationError, field):
                    validate_catalog(self.index, self.validator)
        profile = {**self.profile, "license": "   "}
        self.write_catalog(self.write_profile(self.entry["path"], profile))
        with self.assertRaisesRegex(ValueError, "needs a license"):
            validate_catalog(self.index, self.validator)

    def test_catalog_rejects_unindexed_profiles_and_duplicate_versions(self):
        duplicate = self.write_profile("library/temperature-ventilation-0.1.0.json", self.profile)
        self.write_catalog(self.entry)
        with self.assertRaisesRegex(ValueError, "Unindexed profiles"):
            validate_catalog(self.index, self.validator)
        self.write_catalog(self.entry, duplicate)
        with self.assertRaisesRegex(ValueError, "Duplicate catalog profile version"):
            validate_catalog(self.index, self.validator)


class ProfileLibraryTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.directory = Path(temporary.name)
        self.library = self.directory / "library"
        self.base = ROOT / "profiles/examples/temperature-ventilation.json"
        self.base_profile = load_profile(self.base)

    def call(self, *args, success=True):
        result = subprocess.run([sys.executable, str(ROOT / "tools/profile_library.py"), *map(str, args)],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode == 0, success, result.stderr)
        return result

    def test_clone_archive_restore_and_exclusive_destinations(self):
        clone = self.directory / "clone.json"
        self.call("clone", self.base, clone, "--id", "home-ventilation", "--version", "1.0.0")
        cloned = load_profile(clone)
        self.assertEqual(cloned, {**self.base_profile, "id": "home-ventilation", "version": "1.0.0"})
        self.call("archive", clone, "--library", self.library)
        changed = self.directory / "changed.json"
        self.call("clone", self.base, changed, "--id", "home-ventilation", "--version", "1.1.0")
        self.call("archive", changed, "--library", self.library)
        restored = self.directory / "restored.json"
        self.call("restore", "home-ventilation", "1.0.0", restored, "--library", self.library)
        self.assertEqual(restored.read_bytes(), clone.read_bytes())
        self.call("archive", clone, "--library", self.library, success=False)
        self.call("restore", "home-ventilation", "1.1.0", restored, "--library", self.library, success=False)
        self.assertEqual(restored.read_bytes(), clone.read_bytes())

    def test_archive_rejects_invalid_or_identity_mismatched_files(self):
        invalid = self.directory / "invalid.json"
        invalid.write_text(json.dumps({**self.base_profile, "wifi_password": "secret"}), encoding="utf-8")
        result = self.call("archive", invalid, "--library", self.library, success=False)
        self.assertNotIn("secret", result.stderr)
        self.assertFalse(self.library.exists())
        stored = Path(self.call("archive", self.base, "--library", self.library).stdout.strip())
        stored.write_text(json.dumps({**self.base_profile, "version": "1.0.0"}), encoding="utf-8")
        destination = self.directory / "restored.json"
        result = self.call("restore", self.base_profile["id"], self.base_profile["version"], destination,
                           "--library", self.library, success=False)
        self.assertIn("identity", result.stderr)
        self.call("restore", "../outside", self.base_profile["version"], destination,
                  "--library", self.library, success=False)
        self.assertFalse(destination.exists())

    def test_library_rejections_hide_profile_content_and_storage_paths(self):
        marker = "private_network"
        source = self.directory / f"{marker}.json"
        destination = self.directory / "clone.json"
        invalid = copy.deepcopy(self.base_profile)
        invalid["automation"]["exhaust_fan"]["rules"][0]["sensor_role"] = marker
        source.write_text(json.dumps(invalid), encoding="utf-8")
        commands = [
            ("clone", source, destination, "--id", "new-profile", "--version", "1.0.0"),
            ("archive", source, "--library", self.library),
            ("restore", marker.replace("_", "-"), "1.0.0", destination, "--library", self.directory / marker),
        ]
        for args in commands:
            with self.subTest(command=args[0]):
                result = self.call(*args, success=False)
                self.assertEqual(result.stdout, "")
                self.assertTrue(result.stderr.strip())
                self.assertNotIn(marker, result.stderr)
                self.assertFalse(destination.exists())
                self.assertFalse(self.library.exists())


class ProfileContractTest(unittest.TestCase):
    def test_portable_validator_matches_controller_binding_contract(self):
        validator = profile_validator()
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "profile.json"
            for name, raw, binding_status, _ in profile_cases():
                with self.subTest(name=name):
                    path.write_bytes(raw)
                    if binding_status == 200:
                        validate_profile(load_profile(path), validator, HOST_FIRMWARE_VERSION)
                    else:
                        with self.assertRaises((ValueError, ValidationError)):
                            validate_profile(load_profile(path), validator, HOST_FIRMWARE_VERSION)


if __name__ == "__main__":
    unittest.main()

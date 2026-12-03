import copy
import sys
import tempfile
import unittest
from pathlib import Path

from jsonschema import ValidationError

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from validate_profiles import MAX_PROFILE_BYTES, ROOT, load_profile, profile_validator, validate_profile


class ProfileFormatTest(unittest.TestCase):
    def setUp(self):
        self.profile = load_profile(ROOT / "profiles/examples/temperature-ventilation.json")
        self.validator = profile_validator()

    def validate(self):
        validate_profile(self.profile, self.validator)

    def test_provided_example(self):
        self.validate()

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


if __name__ == "__main__":
    unittest.main()

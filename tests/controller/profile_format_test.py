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

    def test_reject_oversized_duplicate_and_non_finite_input(self):
        with tempfile.TemporaryDirectory() as tmp:
            sample = Path(tmp) / "profile.json"
            for text in (" " * (MAX_PROFILE_BYTES + 1), '{"a":1,"a":2}', '{"a":1e309}', '{"a":NaN}'):
                with self.subTest(text=text[:32]):
                    sample.write_text(text, encoding="utf-8")
                    with self.assertRaises(ValueError):
                        load_profile(sample)


if __name__ == "__main__":
    unittest.main()

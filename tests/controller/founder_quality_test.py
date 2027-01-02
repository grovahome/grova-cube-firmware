import gzip
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import check_founder_quality as quality


class FounderQualityTests(unittest.TestCase):
    def test_section_accounting(self):
        sample = "".join(f"{key} 10 1000\n" for key in sorted(set(quality.FLASH + quality.RAM)))
        result = quality.sections(sample + ".dram0.dummy 9999 0\n")
        self.assertEqual(result, dict(static_ram_bytes=30, flash_bytes=50))
        for wrong in (sample + sample, sample.replace(".dram0.data", ".absent"), sample.replace("10 ", "-1 ")):
            with self.assertRaises(ValueError):
                quality.sections(wrong)

    def test_binary_matches_http(self):
        page = b"<!doctype html> " * 400
        packed = gzip.compress(page)
        self.assertEqual(quality.dashboard(b"app" + packed, packed, page)["html_bytes"], len(page))
        for app in (page, packed + page, packed + packed):
            with self.assertRaises(ValueError):
                quality.dashboard(app, packed, page)
        with self.assertRaises(ValueError):
            quality.dashboard(packed, packed, page + b"!")

    def test_limits_and_incomplete_run(self):
        data = {key: rule[2] if rule[2] is not None else 10**9 for key, rule in quality.BUDGETS.items()}
        data.update(dashboard_downloads=32, status_requests=128)
        self.assertEqual(quality.report(data)[1], [])
        for key in data:
            if key == "status_host_p95_us":
                continue
            over = {**data, key: data[key] + 1}
            if key in quality.BUDGETS:
                self.assertEqual(quality.report(over)[1], [key])
            else:
                with self.assertRaises(ValueError):
                    quality.report(over)
        for invalid in (False, None, -1):
            with self.assertRaises(ValueError):
                quality.report({**data, "retained_external_blocks": invalid})


if __name__ == "__main__":
    unittest.main()

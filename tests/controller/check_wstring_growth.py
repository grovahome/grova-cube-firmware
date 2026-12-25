"""Check large responses against the ESP32 Arduino String used by Founder."""

import argparse
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tests"))
sys.path.insert(0, str(ROOT / "tools"))
from host_build import build_directory
from founder_wstring import founder_wstring


CHECK = r"""
#include <cassert>
#include <cstdio>
#include <string>
#include "WString.h"
#include "stdlib_noniso.h"

// ESP32 newlib supplies these two integer conversions.
extern "C" char* itoa(int n, char* text, int base) { return ltoa(n, text, base); }
extern "C" char* utoa(unsigned n, char* text, int base) { return ultoa(n, text, base); }

static bool matches(const String& text, const std::string& expected) {
    if (text.length() == expected.size() &&
        !memcmp(text.c_str(), expected.c_str(), expected.size() + 1)) return true;
    fprintf(stderr, "String growth corrupted %zu bytes, reported length %u\n",
            expected.size(), text.length());
    return false;
}

int main() {
    const std::string fragment(128, 'x');
    for (const unsigned length : {65535u, 65536u, 65537u, 87168u, 131072u, 325670u}) {
        std::string expected(length, 'a');
        for (unsigned i = 0; i < length; ++i) expected[i] += i % 23;
        String reserved(expected.c_str());
        String automatic(expected.c_str());
        assert(reserved.reserve(length + fragment.size()));
        if (!matches(reserved, expected)) return 1;
        // Exercise explicit history reservations and direct appends.
        assert(reserved.concat(fragment.c_str(), fragment.size()));
        assert(automatic.concat(fragment.c_str(), fragment.size()));
        expected += fragment;
        if (!matches(reserved, expected) || !matches(automatic, expected)) return 1;
        assert(!reserved.reserve(4 * 1024 * 1024));
        if (!matches(reserved, expected)) return 1;
    }
    puts("Founder String preserved large responses across reserve, concat and failed growth");
}
"""


def exercise(source, directory, args):
    # Use the SDK's storage, reallocation and conversion code. Only ESP-IDF
    # includes and logging are replaced on this host.
    for name in ("WString.h", "pgmspace.h", "stdlib_noniso.h", "stdlib_noniso.c"):
        (directory / name).write_bytes((args.source / name).read_bytes())
    for name in ("Arduino.h", "esp_system.h"):
        (directory / name).touch()
    (directory / "esp32-hal-log.h").write_text("#define log_e(...)\n#define log_w(...)\n", encoding="utf-8")
    (directory / "WString.cpp").write_text(source, encoding="utf-8")
    (directory / "growth.cpp").write_text(CHECK, encoding="utf-8")
    binary = directory / "growth.exe"
    compiler = [args.compiler] + (["c++"] if args.zig else [])
    subprocess.run([*compiler, "-std=c++11", "-DBOARD_HAS_PSRAM", "-I", directory,
                    "WString.cpp", "stdlib_noniso.c", "growth.cpp", "-o", binary],
                   cwd=directory, check=True)
    return subprocess.run([binary]).returncode


if __name__ == "__main__":
    platformio = Path(os.environ.get("PLATFORMIO_CORE_DIR", Path.home() / ".platformio"))
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", default="g++")
    parser.add_argument("--zig", action="store_true")
    parser.add_argument("--source", type=Path,
                        default=platformio / "packages/framework-arduinoespressif32/cores/esp32")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--stock", action="store_true",
                      help="Reproduce the original 64 KiB truncation (expect exit 1)")
    mode.add_argument("--generated", type=Path, help="Check the source emitted by the PlatformIO build")
    args = parser.parse_args()
    original = (args.source / "WString.cpp").read_text(encoding="utf-8")
    source = original if args.stock else founder_wstring(original)
    if args.generated and args.generated.read_text(encoding="utf-8") != source:
        parser.error("The compiled Founder String source differs from the pinned adaptation")
    with build_directory("grova-string-") as directory:
        sys.exit(exercise(source, directory, args))

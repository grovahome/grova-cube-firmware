# Contributing to GROVA Core

GROVA is an open-source controller project. Keep changes focused, describe the
user-visible behavior and distinguish software verification from physical acceptance.

## Set up

- Install Python 3.11, PlatformIO Core 6.1.19, a C++17 host compiler, and Node.js 22 with npm to match CI.
- Build `pio run -e grova_founder_s3` to compile the current application and install
  its dependencies, including the ArduinoJson headers used by host tests.
- Run `npm ci` and `npx playwright install chromium firefox webkit` for
  [browser tests](docs/browser-checks.md). Linux may require `--with-deps`
  for system dependencies.

The diagnostic target is `grova_founder_s3_bringup`; `grova_core_v1` is the frozen
legacy reference. These existing build names are retained for compatibility.

## Check a change

```sh
pio run -e grova_founder_s3
mkdir -p .cache/browser
python tests/controller/run_tests.py --blank-output .cache/browser/blank.json --dashboard-gzip .cache/browser/dashboard.html.gz
python tests/host/run_tests.py
python tests/controller/check_web.py
node --test tests/controller/dashboard_translations_test.cjs
node tests/controller/check_history_report.cjs
npm run test:browser -- --blank .cache/browser/blank.json --dashboard-gzip .cache/browser/dashboard.html.gz
npm run test:browser -- --blank .cache/browser/blank.json --suite core_layout --engine firefox
npm run test:browser -- --blank .cache/browser/blank.json --suite core_layout --engine webkit
git diff --check
```

The browser fixtures stay in the ignored `.cache/browser/` directory.
Host runners default to `g++`. On Linux and
macOS, the native controller harness uses the zlib headers and library to
test the actual compressed dashboard (`zlib1g-dev` on Debian and Ubuntu).
Zig users can pass
`--compiler /path/to/zig --zig`. The browser runner accepts `--browser /path/to/browser`
and `--playwright /path/to/playwright` for existing local installations.

CI builds all three targets and also compiles the embedded pump suite with
`--without-uploading --without-testing`. Host and browser checks are hardware-free.
See [tests/README.md](tests/README.md) before working with embedded tests. Firmware
uploads, load tests and restore operations on a real controller require a separate,
deliberate hardware procedure; do not use them as routine software checks.

## PlatformIO checks on GitHub

Pull requests always run the full checks. A branch push can share a running
pull request build when the repository, branch and commit match and the
commit already contains the PR base. Follow the link in the push summary
for the test result. The two workflow entries remain visible. If GitHub
cannot confirm coverage, the push runs the full checks. Pushes to the
default branch, tags and manual reruns also run independently.

Before pushing, run `python tests/controller/http_routes_test.py` and, with
GCC, `g++ -std=c++17 -Wall -Wextra -Isrc -fsyntax-only tests/controller/http_request_test.cpp`.
These quick checks run before the dependency installs in CI. To test the
push decision offline, run `python tests/controller/ci_pr_run_test.py`.

After changing mocked status, use `refresh_fixture.cjs` to drain the previous
request and read the new data. Keep explicit calls to `refresh()` for tests
that exercise the lock or timeout itself. The browser runner reports the
first failed suite and stops a stalled suite after three minutes. It never
repeats a failed test automatically.

## Organization and style

- Current application: `src/controller/`; shared and legacy services: `src/modules/`.
- Use lowercase snake_case for C++/Python filenames and kebab-case for documentation.
- Keep text files in UTF-8 with LF line endings; `.gitattributes` enforces LF.
- Preserve the separation between board drivers, devices, automation and interface.
- Preserve configuration compatibility, sensor identity and restart protection.
- Add or update meaningful regression coverage when behavior changes; pure prose or
  filename changes do not need tests that merely repeat the implementation.
- Keep generated files, credentials and board overrides out of Git.

See [repository conventions](docs/repository-conventions.md) for details.

## Propose a change

Use a focused branch and pull request. Explain the problem, resulting behavior and
checks performed. Update the relevant documentation and the Unreleased section of
the [changelog](CHANGELOG.md). Target `main` for current controller work. The frozen `legacy/core-v1` branch
is retained as a reference and does not receive routine feature changes.
Keep physical acceptance claims limited to tests that were actually performed.

For profile submissions, follow the [profile catalog review and validation workflow](docs/PROFILE_FORMAT.md#profile-catalog).

The firmware is distributed under the [GPL-3.0 license](LICENSE).

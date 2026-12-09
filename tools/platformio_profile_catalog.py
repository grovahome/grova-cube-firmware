"""Build the bundled profile catalog and compressed dashboard for Founder."""

import subprocess
from pathlib import Path

Import("env")

project = Path(env.subst("$PROJECT_DIR"))
destination = Path(env.subst("$BUILD_DIR")) / "grova_generated"
for generator in ("embed_profile_catalog.py", "embed_dashboard.py"):
    subprocess.run([env.subst("$PYTHONEXE"), str(project / "tools" / generator), str(destination)], check=True)
env.Append(CPPPATH=[str(destination)])

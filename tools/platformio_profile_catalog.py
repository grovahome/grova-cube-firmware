"""Generate the read-only catalog header before compiling Founder firmware."""

import subprocess
from pathlib import Path

Import("env")

project = Path(env.subst("$PROJECT_DIR"))
destination = Path(env.subst("$BUILD_DIR")) / "grova_generated"
subprocess.run([env.subst("$PYTHONEXE"), str(project / "tools" / "embed_profile_catalog.py"),
                str(destination)], check=True)
env.Append(CPPPATH=[str(destination)])

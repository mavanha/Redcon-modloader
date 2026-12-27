"""Compile loader classes against the SDK, keeping game stubs out of the DEX."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parent
parser = argparse.ArgumentParser()
parser.add_argument("sdk", type=Path)
sdk = parser.parse_args().sdk
android = sdk / "platforms/android-35/android.jar"
d8 = sdk / "build-tools/35.0.0" / ("d8.bat" if os.name == "nt" else "d8")
with tempfile.TemporaryDirectory() as tmp:
    out = Path(tmp)
    stubs = [s for s in (root / "stubs").rglob("*.java")
             if s.relative_to(root / "stubs").parts[0] not in ("android", "org")]
    sources = [*stubs, *root.glob("src/**/*.java"), root / "shared/FortStore.java"]
    subprocess.run(["javac", "--release", "11", "-cp", android, "-d", out, *sources], check=True)
    subprocess.run([d8, "--min-api", "29", "--lib", android, "--classpath", out,
                    "--output", out, *(out / "redcon").rglob("*.class")], check=True)
    shutil.copyfile(out / "classes.dex", root / "classes2.dex")

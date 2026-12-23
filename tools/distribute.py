"""Sign locally outside sync folders, then verify each extracted app."""
from pathlib import Path
from tempfile import TemporaryDirectory, mkdtemp
import subprocess
import sys

root = Path(__file__).resolve().parents[1]

def run(*args):
    subprocess.run(args, check=True, cwd=root)

def main():
    # File providers may add FinderInfo while codesign is walking an app.
    with TemporaryDirectory(prefix="lsx-build-") as scratch:
        stage = Path(scratch).resolve()  # Give both Swift invocations one canonical module path.
        for script in ("package.py", "monitorbuild.py"):
            run(sys.executable, "-I", "-B", root / "tools" / script, stage)
        out = Path(mkdtemp(prefix="output.", dir=root / "build"))
        for name in ("LSX Deck.app", "LSX Monitor.app"):
            app = stage / name
            archive = out / (name + ".zip")
            run("/usr/bin/codesign", "--verify", "--deep", "--strict", app)
            run("/usr/bin/ditto", "-c", "-k", "--keepParent", "--norsrc", "--noextattr", app, archive)
            run("/usr/bin/ditto", "-x", "-k", archive, stage / "unpacked")
            run("/usr/bin/codesign", "--verify", "--deep", "--strict", stage / "unpacked" / name)
        print("Verified local application archives in", out)

if __name__ == "__main__":
    main()

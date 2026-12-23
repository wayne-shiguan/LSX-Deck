"""Verify opt-in configuration and missing-profile behavior. Uses a temporary HOME."""
import json
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
HOST = "lsxii-" + "0"*12 + ".local"
NAME = "Studio 小音箱"

with TemporaryDirectory() as home:
    def run(script, *args, text="", status=0):
        env = dict(os.environ, HOME=home)
        proc = subprocess.run([sys.executable, "-I", "-B", ROOT / script, *args],
                              env=env, input=text, text=True, capture_output=True, timeout=15)
        assert proc.returncode == status, (script, proc.returncode, proc.stderr)
        return proc.stdout

    profile = Path(home) / "Library/Application Support/LSX Deck/speaker.json"
    assert json.loads(run("src/driver.py", "380", status=64))["reason"] == "no-profile"
    assert json.loads(run("src/speaker.py", text="{}\n"))["issue"] == "no-profile"
    assert not profile.exists()
    run("tools/configure.py", "--manual", text=f"{NAME}\n{HOST}\nn\n")
    assert not profile.exists()
    run("tools/configure.py", "--manual", text=f"{NAME}\n{HOST}.\ny\n")
    assert profile.stat().st_mode & 0o777 == 0o600
    assert json.loads(profile.read_text()) == dict(name=NAME,host=HOST)
    os.environ["HOME"] = home
    sys.path.insert(0,str(ROOT/"src"))
    import receiver
    assert (receiver.NAME,receiver.HOSTNAME) == (NAME,HOST)
    for bad in ("", "localhost", "192.0.2.2", "http://example.invalid", "lsxii-.local", None):
        profile.write_text(json.dumps(dict(name=NAME,host=bad)))
        assert receiver.read() == ("","")
    profile.write_text("invalid")
    assert receiver.read() == ("","")
    print("PASS opt-in only, local profile, name and host checks, permissions and missing profile")

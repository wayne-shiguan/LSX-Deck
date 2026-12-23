"""Private receiver profile. No home network identifiers belong in the Git tree."""
import json
from pathlib import Path
import re

PROFILE = Path.home() / "Library/Application Support/LSX Deck/speaker.json"

def check(name,host):
    if not isinstance(name,str) or not name.strip() or len(name)>128 or not name.isprintable():
        raise ValueError("Please enter the exact speaker display name.")
    if not isinstance(host,str): raise ValueError("Invalid host.")
    host=host.strip().lower().rstrip('.')
    if not re.fullmatch(r'lsxii-[a-f0-9]{12}\.local',host):
        raise ValueError("Expected the LSX II Bonjour name, lsxii-<12 hex digits>.local.")
    return name.strip(),host

def read(path=PROFILE):
    try:
        profile=json.loads(path.read_text(encoding="utf-8"))
        return check(profile["name"],profile["host"])
    except (OSError,KeyError,ValueError,TypeError):
        return "", ""

NAME, HOSTNAME = read()

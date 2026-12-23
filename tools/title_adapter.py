"""Build the read-only now-playing consumer from pinned, BSD-licensed sources."""
from pathlib import Path
import hashlib
import os
import plistlib
import shutil
import subprocess
import tarfile
import tempfile

VERSION = "0.9.1"
SHA256 = "f8f5e10fe179740d33fe5f70742e8fd042a2879241877e750be6c74c13a0e385"
URL = f"https://codeload.github.com/ungive/mediaremote-adapter/tar.gz/refs/tags/v{VERSION}"
SOURCES = ["adapter/"+s for s in ("env","get","globals","keys","now_playing","stream","commands")]
SOURCES += ["private/MediaRemote","utility/Debounce","utility/helpers"]


def install(base, app):
    cache = base / "build" / ("metadata-" + VERSION)
    cache.mkdir(parents=True, exist_ok=True)
    archive = cache / "upstream.tar.gz"
    if not archive.is_file():
        with tempfile.TemporaryDirectory(dir=cache) as temp:
            f = Path(temp) / "source"
            subprocess.run(["/usr/bin/curl","--fail","--show-error","--silent","--location",
                            "--proto","=https","--max-time","90","--max-filesize","5242880",
                            "--output",f,URL],check=True)
            if hashlib.sha256(f.read_bytes()).hexdigest()!=SHA256:
                raise ValueError("Unexpected metadata source archive. Stopping.")
            os.replace(f,archive)
    if hashlib.sha256(archive.read_bytes()).hexdigest()!=SHA256:
        raise ValueError("Invalid metadata source cache. Check "+str(archive))
    name = "MediaRemoteAdapter"
    res = app / "Contents" / "Resources" / "NowPlaying"
    res.mkdir(exist_ok=True, parents=True)
    fw = app / "Contents" / "Frameworks" / (name+".framework")
    current = fw / "Versions" / "A"
    (current / "Resources").mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(prefix="lsx-title-") as scratch:
        folder = Path(scratch).resolve()
        root = folder / ("mediaremote-adapter-" + VERSION)
        with tarfile.open(archive,"r:gz") as t:
            # Only copy the upstream headers, selected translation units,
            # official CLI wrapper and license. No build scripts are run.
            for member in t:
                if not member.isfile():
                    continue
                dst = (folder / member.name).resolve()
                if root not in dst.parents:
                    raise ValueError("Unexpected path")
                rel = dst.relative_to(root).as_posix()
                if not (rel in ("LICENSE","bin/mediaremote-adapter.pl")
                        or rel in ["src/"+s+".m" for s in SOURCES]
                        or (rel.startswith(("src/","include/")) and rel.endswith(".h"))):
                    continue
                dst.parent.mkdir(parents=True,exist_ok=True)
                with t.extractfile(member) as f:
                    dst.write_bytes(f.read())
        shutil.copyfile(root/"LICENSE",res/"LICENSE-mediaremote-adapter.txt")
        shutil.copyfile(root/"bin/mediaremote-adapter.pl",res/"mediaremote-adapter.pl")
        subprocess.run(["/usr/bin/clang","-O2","-fobjc-arc","-fvisibility=default","-Iinclude","-Isrc",
                        "-mmacosx-version-min=26.0","-framework","Foundation","-framework","AppKit",
                        "-framework","UniformTypeIdentifiers","-dynamiclib",
                        "-install_name","@rpath/"+name+".framework/Versions/A/"+name,
                        *["src/"+s+".m" for s in SOURCES],"-o",current/name],cwd=root,check=True)
    meta = dict(CFBundleExecutable=name, CFBundleIdentifier="org.lsxdeck.MediaRemoteAdapter",
                CFBundlePackageType="FMWK",CFBundleVersion=VERSION,CFBundleName=name,
                CFBundleShortVersionString=VERSION)
    (current/"Resources/Info.plist").write_bytes(plistlib.dumps(meta))
    for src,dst in (("A",fw/"Versions/Current"),("Versions/Current/Resources",fw/"Resources"),
                    ("Versions/Current/"+name,fw/name)):
        if dst.is_symlink() and os.readlink(dst)==src:
            continue
        dst.symlink_to(src)
    subprocess.run(["/usr/bin/codesign","--force","--sign","-","--timestamp=none",fw],check=True)
    subprocess.run(["/usr/bin/codesign","--verify","--strict",fw],check=True)

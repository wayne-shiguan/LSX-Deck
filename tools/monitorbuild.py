from pathlib import Path
import sys,plistlib,subprocess,shutil
root=Path(__file__).resolve().parents[1]
stage=Path(sys.argv[1])
app=stage/'LSX Monitor.app'
res=app/'Contents/Resources'
exe=app/'Contents/MacOS/LSXMonitor'
exe.parent.mkdir(exist_ok=True,parents=True);res.mkdir(exist_ok=True,parents=True)
def run(*args):subprocess.run(args,check=True)
frameworks='Cocoa QuartzCore Metal CoreVideo AVFoundation CoreMedia ScreenCaptureKit'.split()
run('/usr/bin/clang++','-std=c++17','-mmacosx-version-min=26.0','-fobjc-arc','-O2',*sum((['-framework',f] for f in frameworks),[]),root/'src/Monitor.mm','-o',exe)
meta=dict(CFBundleName="LSX Monitor",CFBundleDisplayName="LSX 同步监看",CFBundleExecutable="LSXMonitor",CFBundleIconFile='Monitor.icns',CFBundleIdentifier="io.github.lsxdeck.LSXMonitor",NSHighResolutionCapable=True,NSPrincipalClass='NSApplication',NSApplicationSupportsSecureRestorableState=False,CFBundlePackageType='APPL',CFBundleShortVersionString="1.2",CFBundleVersion="12",LSMinimumSystemVersion='26.0',NSScreenCaptureUsageDescription="只在本机延后显示你选择的单个窗口，让连续回看的画面和音箱对齐。没有录制或网络输出。")
(app/'Contents/Info.plist').write_bytes(plistlib.dumps(meta))
if not (res/'Monitor.icns').exists():
    icons=stage/'Monitor.iconset';icons.mkdir(exist_ok=True)
    run('/usr/bin/swiftc','-module-cache-path',stage/'modules',root/'tools/MonitorIcon.swift','-o',stage/'make-monitor-icon')
    run(stage/'make-monitor-icon',icons)
    run('/usr/bin/iconutil','-c','icns',icons,'-o',res/'Monitor.icns')
run('/usr/bin/codesign','--force','--sign','-','--timestamp=none',app)
run('/usr/bin/codesign','--verify','--deep','--strict',app)

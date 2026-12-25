"""Stage a local, signed, relocatable macOS application. No global installs."""
import os,sys,subprocess,plistlib,pathlib,shutil,stat
P=pathlib.Path
base=P(__file__).resolve().parents[1]
sys.path.insert(0,str(base/'tools'))
import title_adapter
stage=P(sys.argv[1]).resolve()
main=stage/'LSX Deck.app'
marker=stage/'LSX Marker.app'
py=P(sys.base_prefix)
env=base/'build/airenv/lib/python3.12/site-packages'
os.chdir(base)
def call(*args):subprocess.run(list(map(str,args)),check=True)
def cp(a,b):
    b.parent.mkdir(parents=True,exist_ok=True)
    shutil.copyfile(a,b)
    os.chmod(b,0o755 if os.access(a,os.X_OK) else 0o644)
    return b
def copytree(src,dest,omit):
    for root,dirs,files in os.walk(src):
        dirs[:]=[d for d in dirs if d not in omit and d!='__pycache__' and not d.startswith('numpy')]
        for f in files:
            if f.endswith(('.pyc','.pyo','.pth','.a','.pyi')) or f in ('.DS_Store','_virtualenv.py'):continue
            srcfile=P(root)/f
            cp(srcfile,dest/srcfile.relative_to(src))
def sign(p):
    call('/usr/bin/codesign','--force','--sign','-','--timestamp=none',p)
    call('/usr/bin/codesign','--verify','--strict',p)
def app(root,display,name,ident,src,more):
    con=root/'Contents';exe=con/'MacOS'/name
    exe.parent.mkdir(exist_ok=True,parents=True)
    call('/usr/bin/clang++','-std=c++17','-O2','-fobjc-arc','-mmacosx-version-min=26.0','-framework','Cocoa','-framework','ApplicationServices','-framework','CoreAudio','-framework','AVFoundation',src,'-o',exe)
    meta=dict(CFBundleDisplayName=display,CFBundleName=display,CFBundleExecutable=name,CFBundleIdentifier=ident,CFBundleVersion='1',CFBundleShortVersionString='1.0',CFBundlePackageType='APPL',LSMinimumSystemVersion='26.0',LSUIElement=True,NSHighResolutionCapable=True,NSPrincipalClass='NSApplication',**more)
    if name=='LSXDeck':meta.update(CFBundleVersion='36',CFBundleShortVersionString='3.3.0')
    (con/'Info.plist').write_bytes(plistlib.dumps(meta))
app(marker,'LSX Marker','LSXMarker','io.github.lsxdeck.LSXMarker','checks/Source.mm',{})
sign(marker)
app(main,'LSX Deck','LSXDeck','io.github.lsxdeck.LSXDeck','src/Deck.mm',dict(
    CFBundleIconFile='LSX.icns',
    NSAppleEventsUsageDescription='仅控制你送往音箱的「音乐」App，读取当前歌名与收藏状态，在按键时播放、暂停、切歌、收藏、取消收藏或减少推荐。',
    NSAudioCaptureUsageDescription='把你选中的应用声音送到这对 KEF 或本机耳机。只在本机分流，不采集画面，不保存录音。',
    NSLocalNetworkUsageDescription='在局域网连接 LSX II，读取和调节音箱音量，播放你指定的声音。',
    NSBonjourServices=['_airplay._tcp','_raop._tcp']))
res=main/'Contents/Resources'
res.mkdir(parents=True,exist_ok=True)
for f in ('driver.py','air.py','speaker.py'):cp(base/'src'/f,res/f)
cp(base/'src/receiver.py',res/'receiver.py')
if (base/'README.md').exists():cp(base/'README.md',res/'README.md')
if not (res/'LSX.icns').exists():
    icons=stage/'LSX.iconset';icons.mkdir(exist_ok=True)
    call('/usr/bin/swiftc','-module-cache-path',stage/'modules','tools/Icon.swift','-o',stage/'write-icon')
    call(stage/'write-icon',icons)
    call('/usr/bin/iconutil','-c','icns',icons,'-o',res/'LSX.icns')
runtime=res/'Runtime';binary=runtime/'bin/python3.12'
if not (runtime/'lib/python3.12/site-packages/pyatv/__init__.py').exists():
    cp(py/'bin/python3.12',binary)
    cp(py/'lib/libpython3.12.dylib',runtime/'lib/libpython3.12.dylib')
    copytree(py/'lib/python3.12',runtime/'lib/python3.12',{'site-packages','idlelib','tkinter','test','tests','ensurepip','turtledemo','venv','config-3.12-darwin'})
    copytree(env,runtime/'lib/python3.12/site-packages',{'tests'})
call(binary,'-I','-B','-c','import sys;sys.path.insert(0,'+repr(str(res))+');import pyatv,driver,air,speaker;print("Runtime ready",sys.prefix,air.FS)')
title_adapter.install(base,main)
sign(main)
print('OK',main)

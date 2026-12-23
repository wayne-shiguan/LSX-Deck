"""Build a copy of the real transport with in-memory boundaries for menu and Apple events.
Never touches a running music app. This is not a test of macOS permission grants.
"""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

base=Path(__file__).resolve().parents[1]
def part(s,a,b,repl):
    i=s.index(a)
    j=s.index(b,i+len(a))
    return s[:i]+repl+s[j:]

with TemporaryDirectory(prefix="lsx-events-") as tmp:
    dest=Path(tmp)
    for k in ('PlayerPolicy.hpp',):
        (dest/k).write_bytes((base/'src'/k).read_bytes())
    apple=(base/'src/AppleMusic.hpp').read_text()
    apple=part(apple,'    explicit MusicClient','    static Desc *property',"""
    explicit MusicClient(NSRunningApplication *p):app(p),target(nil){}
    bool permitted(bool prompt)const{return permittedByDouble;}
""")
    apple=part(apple,'        if(!target||app.terminated)','    Desc *get(', """
        return replyToEvent(family,verb,object,value);
    }
""")
    (dest/'AppleMusic.hpp').write_text(apple)
    menus=(base/'src/Transport.hpp').read_text()
    menus=part(menus,'static NSRunningApplication *player','static NSArray *children',"""
static id attribute(id item,CFStringRef key){return [item objectForKey:(__bridge NSString*)key];}
""")
    menus=part(menus,'static bool requestAccess','struct NativeMenu', '')
    menus=part(menus,'        if(!target||target.terminated','        id menu=findMenu',"""
        if(!target||target.terminated||![target.bundleIdentifier isEqual:bundle(Cloud)]||!permittedByDouble)return false;
        info.access=true;
        id app=menuTree;
""")
    menus=part(menus,'        auto ref=','    }\n};',"""
        return menuEvent(i);
""")
    (dest/'Transport.hpp').write_text(menus)
    for restricted in ['AXUIElementPerformAction','AXUIElementCreateApplication','AXIsProcessTrusted','sendEventWithOptions','AEDeterminePermissionToAutomateTarget','runningApplicationsWithBundleIdentifier']:
        assert restricted not in (menus+apple)
    test=dest/'fake.mm'
    test.write_text((base/'checks/player_doubles.mm').read_text())
    exe=dest/'fake'
    subprocess.run(['/usr/bin/clang++','-std=c++17','-O1','-fobjc-arc','-framework','Cocoa','-framework','ApplicationServices',test,'-o',exe],check=True)
    subprocess.run([exe],check=True,timeout=18)

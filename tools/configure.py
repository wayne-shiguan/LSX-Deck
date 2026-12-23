"""Write a single local profile outside the source and signed app. No speaker commands."""
import json,os,sys,tempfile,re
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"src"))
from receiver import PROFILE,check

def discover():
    from zeroconf import Zeroconf, ServiceBrowser, ServiceListener, IPVersion
    import time
    found={}
    class Listener(ServiceListener):
        def add_service(self,zc,kind,name):
            info=zc.get_service_info(kind,name,timeout=1400)
            if not info or not info.server:return
            host=info.server.rstrip('.').lower()
            if not re.fullmatch(r'lsxii-[a-f0-9]{12}\.local',host):return
            title=name.removesuffix('.'+kind)
            try:found[host]=check(title,host)
            except ValueError:return
        def update_service(self,*args):self.add_service(*args)
        def remove_service(self,*args):pass
    print("Looking for LSX II AirPlay announcements for 5 seconds…")
    with Zeroconf(ip_version=IPVersion.V4Only) as zc:
        browser=ServiceBrowser(zc,"_airplay._tcp.local.",Listener())
        time.sleep(5)
        browser.cancel()
    return sorted(found.values())

def main():
    choices=[] if '--manual' in sys.argv[1:] else discover()
    for i,(label,h) in enumerate(choices,1):print(f"{i}  {label}   ({h})")
    selection=input("Number or Return to enter manually: ").strip() if choices else ""
    if selection:
        if not selection.isdecimal() or not 1<=int(selection)<=len(choices):raise SystemExit("Invalid number.")
        name,host=choices[int(selection)-1]
    else:
        name,host=check(input("Exact AirPlay display name: "),input("LSX II Bonjour hostname: "))
    print(f"{name}  /  {host}")
    if input("Save as your local receiver? [y/N] ").strip().lower()!="y": return
    PROFILE.parent.mkdir(parents=True,exist_ok=True,mode=0o700)
    fd,tmp=tempfile.mkstemp(dir=PROFILE.parent,prefix=".setup-")
    try:
        with os.fdopen(fd,"w",encoding="utf-8") as out:
            json.dump(dict(name=name,host=host),out,ensure_ascii=False)
        os.replace(tmp,PROFILE)
    finally:
        Path(tmp).unlink(missing_ok=True)
    print("Saved. Relaunch LSX Deck to use the new profile.")
if __name__=="__main__":main()

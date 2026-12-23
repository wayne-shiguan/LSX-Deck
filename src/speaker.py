"""Local control for the paired LSX. No PCM, system sound controls or volume preferences here."""
import ipaddress, json, pathlib, re, socket, sys, time, urllib.parse, urllib.request

sys.path.insert(0,str(pathlib.Path(__file__).resolve().parent))
from receiver import NAME,HOSTNAME
MODEL = "SP4041"
VOLUME = "player:volume"
SOURCE = "settings:/kef/play/physicalSource"
MUTE = "settings:/mediaPlayer/mute"
HOST = "settings:/kef/host/"
class Unsafe(Exception):
    pass
class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *args): return None

class Speaker:
    def __init__(self, hostname):
        if not re.fullmatch(r"lsxii-[0-9a-f]{12}\.local",hostname):raise Unsafe("target")
        self.host=hostname
        self.checked=None
        self.expires=0
        self.opener=urllib.request.build_opener(urllib.request.ProxyHandler({}),NoRedirect())

    def resolve(self):
        ip=ipaddress.IPv4Address(socket.gethostbyname(self.host))
        if not any(ip in ipaddress.ip_network(net) for net in ("192.168.0.0/16","172.16.0.0/12","10.0.0.0/8")):raise Unsafe('target')
        return str(ip)

    def read(self,path):
        url="http://"+self.ip+"/api/getData?"+urllib.parse.urlencode({"path":path,"roles":"value"})
        with self.opener.open(url,timeout=1.15) as reply:
            raw=json.loads(reply.read(4096))[0]
            return raw[raw["type"]]

    def level(self):
        vol=self.read(VOLUME)
        if type(vol) is not int or not 0<=vol<=100:raise Unsafe('bad-level')
        return vol

    def limits(self):
        limit=self.read(HOST+"volumeLimit")
        if type(limit) is not bool:raise Unsafe('target')
        top=self.read(HOST+"maximumVolume") if limit else 100
        if type(top) is not int or not 0<=top<=100:raise Unsafe("target")
        return top

    def write(self,value):
        if type(value) is not int or not 0<=value<=100:raise Unsafe('bad-level')
        packet={"path":VOLUME,"role":"value","value":{"type":"i32_","i32_":value}}
        req=urllib.request.Request("http://"+self.ip+"/api/setData",json.dumps(packet).encode(),{"Content-Type":"application/json"})
        with self.opener.open(req,timeout=1.25) as reply:
            reply.read(4096)

    def request(self,r):
        self.ip=self.resolve()
        changing="level" in r
        if changing or self.ip!=self.checked or time.monotonic()>self.expires:
            if self.read("settings:/deviceName")!=NAME or self.read(HOST+"modelName")!=MODEL:raise Unsafe("target")
            self.checked=self.ip
            self.expires=time.monotonic()+25
        top=self.limits()
        src=self.read(SOURCE)
        vol=self.level()
        problem=""
        if changing:
            value=r["level"]
            if not isinstance(value,int) or isinstance(value,bool) or not 0<=value<=100:raise Unsafe("bad-level")
            if src=="standby" or src!=r.get("src"):problem="changed"
            elif r.get("base")!=vol:problem="external"
            elif value>top:problem="limited"
            elif abs(time.time()-r.get("at",0))>2.2:problem="expired"
            elif value!=vol:
                # Never repeat an ambiguous write. Read the hardware even on an HTTP timeout.
                try:self.write(value)
                except Exception:problem="unconfirmed"
                for wait in (.045,.11,.18):
                    time.sleep(wait)
                    vol=self.level()
                    if vol==value:
                        problem="";break
                    if vol!=r["base"]:break
                if vol!=value and not problem:problem="limited"
                src=self.read(SOURCE)
        return {"src":src,"volume":vol,"max":top,"muted":bool(self.read(MUTE)),"issue":problem}
def main():
    ctl=Speaker(HOSTNAME) if HOSTNAME else None
    for line in sys.stdin:
        try:
            req=json.loads(line)
            resp=ctl.request(req) if ctl else {"issue":"no-profile"}
        except Unsafe as exc:resp={"issue":str(exc)}
        except Exception:resp={"issue":"offline"}
        print(json.dumps(resp,separators=(',',':')),flush=True)
if __name__=="__main__":main()

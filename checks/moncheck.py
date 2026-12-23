"""Only the app's own generated timing pattern is used. No screen images leave the application."""
import pathlib,subprocess,uuid,time,sys,json
token=uuid.uuid4().hex;folder=pathlib.Path('/private/tmp/lsxmonitor-'+token)
folder.mkdir(mode=0o700)
try:
    subprocess.run(['/usr/bin/open','-ng',sys.argv[1],'--args','--selftest',token,sys.argv[2]],check=True)
    begin=time.monotonic()
    while not (folder/'result').exists():
        if time.monotonic()-begin>16:raise RuntimeError('self-test timeout')
        time.sleep(.1)
    metrics=json.loads((folder/'result').read_text())
    print(json.dumps(metrics,ensure_ascii=False))
    if not metrics['ok']:sys.exit(1)
finally:
    (folder/'result').unlink(missing_ok=True);folder.rmdir()

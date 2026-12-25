import sys; from npp import *
port=int(sys.argv[1]); iso(False,"n%d"%port); d=SP+r"\work\docs%d"%port; os.makedirs(d,exist_ok=True); P=lambda k_,*a: print(k_.ljust(34),*a)
open(d+r"\a.md","w").write("# Doc\n\n"+"text\n\n"*200+"## Low\n\nx\n"); open(d+r"\b.txt","w").write("b")
n=Npp("new",port,[d+r"\b.txt",d+r"\a.md"]); s=n.cur()
def procs():
    o=subprocess.run(["powershell","-NoProfile","-Command",f"Get-CimInstance Win32_Process -Filter \"Name='msedgewebview2.exe'\" | Where-Object {{ $_.CommandLine -like '*npp_new_{port}*' }} | ForEach-Object {{ \"$($_.ProcessId)|$($_.CommandLine)\" }}"],capture_output=True,text=True).stdout.strip().split("\n")
    return [(int(l.split("|",1)[0]),l.split("|",1)[1]) for l in o if "|" in l]
def page(t=12):
    e=time.time()+t
    while time.time()<e:
        try:
            c=CDP(port,timeout=1.5,match=lambda t:"0.0.0.1" in t["url"])
            if c.ev("document.readyState")=="complete" and c.ev("!!window.nmfPreview"): return c
        except Exception: pass
        time.sleep(.1)
try:
    n.cmd("Toggle Rendered View"); c=page(); time.sleep(.5); c.ev("scrollTo(0,3000)"); time.sleep(.6)
    for kind in("renderer","browser"):
        pr=procs(); v=[p for p,l in pr if ("--type=renderer" in l) ] if kind=="renderer" else [p for p,l in pr if "--type=" not in l]
        for p in v: subprocess.run(["taskkill","/F","/PID",str(p)],capture_output=True)
        t=time.time(); c=page(); P(f"killed {kind} ({len(v)} of {len(pr)})","page back:",bool(c),"after %.1f s"%(time.time()-t),"| scrollY",c and c.ev("Math.round(scrollY)"),"| focus",cls(n.focus()) if n.focus() else None); time.sleep(.8)
        n.settext(n.text(s).replace("## Low","## Lower"),s); S(n.h,0x111,41006,0); time.sleep(.6); c=page(); P("  works after that",c and c.ev("document.querySelector('h2').innerText"))
    v=[p for p,l in procs() if "--type=" not in l]; S(n.h,NPPMSG+28,0,0); time.sleep(.4)
    for p in v: subprocess.run(["taskkill","/F","/PID",str(p)],capture_output=True)
    time.sleep(1); S(n.h,NPPMSG+28,0,1); c=page(); P("killed while hidden, then reopened",c and c.ev("document.querySelector('h1').innerText"))
    host=[h for h in kids(n.h) if cls(h)=="NppMarkdownFeaturesWebViewHost"][0]; u.MoveWindow(n.h,0,0,900,600,True); r=W.RECT(); u.GetClientRect(host,C.byref(r)); q=W.RECT(); u.GetClientRect(n.cur(),C.byref(q)); P("resized at once",(r.right,r.bottom)==(q.right,q.bottom),(r.right,r.bottom))
finally: n.close()

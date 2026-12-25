# Seconds until the preview shows pixels: hidden desktop or the real one of this machine
import sys; from npp import *; import PIL.Image as I
where,port=sys.argv[1],int(sys.argv[2]); real=where.startswith("real")
if not real: iso(False,"n%d"%port)
elif not os.environ.get("GITHUB_ACTIONS"): sys.exit("only on GitHub's machines, nobody sits in front of them")
if real:  # Windows' first-run screen covers everything on a fresh machine
    print("closed:",[x for x in("WWAHost.exe","UserOOBEBroker.exe","CloudExperienceHostBroker.exe","SystemSettings.exe") if subprocess.run(["taskkill","/F","/IM",x],capture_output=True).returncode==0]); time.sleep(3)
d=SP+r"\work\docs%d"%port; os.makedirs(d,exist_ok=True); open(d+r"\a.md","w").write("# Doc\n\n"+"some words here\n\n"*60); R=[]
def col(n):
    if real:
        import PIL.ImageGrab as G; f=G.grab(); f.save(SP+r"\work\first_%s.png"%where); im=f
    else:
        f=SP+r"\work\first_%s.png"%where; n.shot(f); im=I.open(f).convert("RGB")
    return len(im.crop((60,130,1200,840)).getcolors(1<<20))
def until(n,ref):
    t=time.time()
    while time.time()-t<12:
        c=col(n)
        if c>30 and c!=ref: return round(time.time()-t,2)
        time.sleep(.03)
    return "never"
for i in range(3):
    n=Npp("new",port+100*i,[d+r"\a.md"]); s=n.cur()
    try:
        u.SetForegroundWindow(n.h); time.sleep(.8); r0=col(n); n.cmd("Toggle Rendered View"); a=until(n,r0); n.cmd("Toggle Rendered View"); time.sleep(.8); n.cmd("Toggle Rendered View"); R.append((a,until(n,r0)))
    finally: n.close()
    time.sleep(1)
print(where,"desktop: seconds to (first show, second show), three starts:",R)

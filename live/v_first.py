# Seconds until the preview's text is on the screen of this machine, with real mouse clicks
import sys; from npp import *; import PIL.ImageGrab as G
where,port=sys.argv[1],int(sys.argv[2])
if not os.environ.get("GITHUB_ACTIONS"): sys.exit("only on GitHub's machines, nobody sits in front of them")
d=SP+r"\work\docs%d"%port; os.makedirs(d,exist_ok=True); open(d+r"\a.md","w").write("# Doc\n\n"+"some words here\n\n"*60); R=[]
def click(x,y): u.SetCursorPos(x,y); _n.lab._sleep(.08); u.mouse_event(2,0,0,0,0); u.mouse_event(4,0,0,0,0)
import npp as _n
def text(): return len(G.grab((285,225,420,850)).convert("RGB").getcolors(1<<20) or [])
def wait(cond,t=12):
    a=time.time()
    while time.time()-a<t:
        if cond(): return round(time.time()-a,2)
    return "never"
for i in range(4):
    n=Npp("new",port+100*i,[d+r"\a.md"])
    try:
        u.keybd_event(0x1B,0,0,0); u.keybd_event(0x1B,0,2,0); time.sleep(.6); 
        for _ in range(20):  # the fresh machine opens windows of its own
            click(1000,15); time.sleep(.6); f=u.GetForegroundWindow()
            if f==n.h and text()<=3: break
         G.grab().save(SP+r"\work\real_%d_source.png"%i); before=text()
        click(852,62); a=wait(lambda: text()>12); G.grab().save(SP+r"\work\real_%d_preview.png"%i); time.sleep(.5); click(852,62); b=wait(lambda: text()<=3); time.sleep(.5); G.grab().save(SP+r"\work\real_%d_back.png"%i); click(852,62); c=wait(lambda: text()>12); R.append((a,b,c)); print("in front:",f==n.h,"| colours before",before,"| preview after",a,"s | source again after",b,"s | second preview after",c,"s")
    finally: n.close()
    time.sleep(1)

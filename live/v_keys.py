import sys; from npp import *
part,port=sys.argv[1],int(sys.argv[2]); iso(False,"n%d"%port); d=SP+r"\work\docs%d"%port; os.makedirs(d,exist_ok=True)
w=lambda n,s: open(d+"\\"+n,"w",encoding="utf-8",newline="\r\n").write(s)
base="# Doc\n\nhello world and more\n\n"+"text\n\n"*150; w("a.md",base); w("b.md","# B\n\nbbb\n"); w("c.txt","plain c\n")
n=Npp(os.environ.get("NMF_VARIANT","new"),port,[d+r"\c.txt",d+r"\b.md",d+r"\a.md"],gui='<GUIConfig name="TaskList">no</GUIConfig>'); s=n.cur(); P=lambda k,*a: print(k.ljust(26),*a)
CTRL=(0x11,0xA2); ALT=(0x12,0xA4); SH=(0x10,0xA0)
title=lambda: os.path.basename(txt(n.h).split(" - ")[0])
def web():
    h=[h for h in kids(n.h) if cls(h)=="Chrome_RenderWidgetHostHWND" and u.IsWindowVisible(h)]; return h[0] if h else None
def key(vk,mods=(),h=None,char=None,sys=False,wait=.45):
    h=h or n.focus() or web(); wt=u.GetWindowThreadProcessId(h,None); me=k.GetCurrentThreadId()
    for t in {n.tid,wt}: u.AttachThreadInput(me,t,True)
    st=(C.c_ubyte*256)()
    for m in mods: st[m]=0x80
    u.SetKeyboardState(st); lp=1|(u.MapVirtualKeyW(vk,0)<<16)|((1<<29) if sys else 0)
    u.PostMessageW(h,0x104 if sys else 0x100,vk,lp)
    if char: u.PostMessageW(h,0x102,ord(char),lp)
    time.sleep(wait); u.PostMessageW(h,0x105 if sys else 0x101,vk,lp|0xC0000000); u.SetKeyboardState((C.c_ubyte*256)())
    for t in {n.tid,wt}: u.AttachThreadInput(me,t,False)
dlgs=lambda: [(txt(h),cls(h),[txt(x)[:160] for x in kids(h) if cls(x)=="Static" and txt(x)][:3]) for h in tops(n.p.pid) if u.IsWindowVisible(h) and cls(h) in("#32770","#32768")]
shown=lambda: any(cls(h)=="NppMarkdownFeaturesWebViewHost" and u.IsWindowVisible(h) for h in kids(n.h))
def on():
    if not shown(): n.cmd("Toggle Rendered View"); time.sleep(.6)
try:
    n.cmd("Toggle Rendered View"); c=CDP(port,match=lambda t:"0.0.0.1" in t["url"]); time.sleep(.8); f=n.focus(); P("focus with preview open",cls(f),"| page has focus:",c.ev("document.hasFocus()"))
    if part=="sweep":
        log=os.environ["NMF_KEY_LOG"]; names={**{c:ord(c) for c in "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"},**{"F%d"%i:0x6F+i for i in range(1,13)},"Tab":9,"Esc":27,"Del":46,"Ins":45,"Back":8,"PgUp":33,"PgDn":34,"Home":36,"Left":37,"Space":32,"Enter":13,"+":0xBB,"-":0xBD,",":0xBC}
        for mn,m in(("plain",()),("Ctrl",CTRL),("Ctrl+Shift",CTRL+SH),("Alt",ALT),("Ctrl+Alt",CTRL+ALT)):
            quiet=[]; kept=[]; fwd=[]
            for nm,vk in names.items():
                if mn=="plain" and len(nm)==1: continue
                b=os.path.getsize(log) if os.path.exists(log) else 0; key(vk,m,sys="Alt" in mn and "Ctrl" not in mn,wait=.09); time.sleep(.03); x=open(log).read()[b:]
                (fwd if "posting" in x else kept if "accel" in x else quiet).append(nm)
            print(mn.ljust(11),"no event:",*quiet,"| page keeps:",*kept,"| forwarded:",*fwd)
        print("windows:",dlgs())
    if part=="seq":
        log=os.environ["NMF_KEY_LOG"]
        for i,(nm,vk,m) in enumerate([("Ctrl+D",0x44,CTRL),("Ctrl+L",0x4C,CTRL),("Ctrl+L",0x4C,CTRL),("Ctrl+D",0x44,CTRL),("Ctrl+D",0x44,CTRL),("Ctrl+D",0x44,CTRL),("Ctrl+K",0x4B,CTRL),("Ctrl+K",0x4B,CTRL),("Ctrl+L",0x4C,CTRL),("F3",0x72,()),("Ctrl+D",0x44,CTRL),("PgDn",0x22,()),("Ctrl+L",0x4C,CTRL)]):
            b=os.path.getsize(log) if os.path.exists(log) else 0; key(vk,m,wait=.3); time.sleep(float(os.environ.get("GAP",".05"))); x=open(log).read()[b:]; print(nm.ljust(8),x.replace("\n"," | "))
    if part=="type":
        for ch in "oops ": key(ord(ch.upper()) if ch!=" " else 0x20,char=ch,wait=.05)
        for vk in(0x2E,0x08,0x0D,0x09): key(vk,wait=.1)
        P("typed in preview","text unchanged:",n.text(s)==base.replace("\n","\r\n"),"| modified:",S(s,2159))
        for ch in "zap": u.PostMessageW(s,0x102,ord(ch),0)
        for vk in(0x2E,0x0D,0x08,0x09): u.PostMessageW(s,0x100,vk,1)
        time.sleep(.4); P("typed at covered editor","text unchanged:",n.text(s)==base.replace("\n","\r\n"),"| modified:",S(s,2159))
        S(n.h,NPPMSG+28,0,1); time.sleep(.6); P("switch to b.md","focus:",cls(n.focus()),"| page:",c.ev("document.querySelector('h1').innerText")); S(n.h,NPPMSG+28,0,0); time.sleep(.5); P("switch to c.txt","focus:",cls(n.focus()),"| preview:",shown())
        key(0x51,h=n.cur(),char="q"); P("typing in c.txt works",repr(n.text()[:12])); S(n.cur(),2176); S(n.h,NPPMSG+28,0,2); time.sleep(.6); P("back to a.md","focus:",cls(n.focus()),"| preview:",shown())
        S(n.h,0x6,1,0); time.sleep(.4); P("window re-activated","focus:",cls(n.focus()))
        n.cmd("Toggle Rendered View"); time.sleep(.4); P("preview closed","focus:",cls(n.focus())); key(0x51,h=s,char="q"); P("typing works again",repr(n.text(s)[:12]))
    if part=="short":
        S(s,2025,S(s,2167,2),0); y=lambda: c.ev("Math.round(scrollY)")
        key(0x22); P("PageDown scrolls page",y()); key(0x24,CTRL); P("Ctrl+Home",y()); key(0x28); P("Down",y())
        key(0xBB,CTRL); time.sleep(.2); P("Ctrl++ zooms page",c.ev("devicePixelRatio"),"| editor zoom:",S(s,2374)); key(0x30,CTRL); time.sleep(.2); P("Ctrl+0",c.ev("devicePixelRatio"))
        key(0x41,CTRL); P("Ctrl+A selects page text",c.ev("getSelection().toString().length")>200,"| editor selection:",S(s,2143),S(s,2145))
        key(0x53,CTRL|SH if False else CTRL+SH+ALT if False else CTRL); P("Ctrl+S","no dialog:",dlgs())
        key(0x09,CTRL); time.sleep(.3); P("Ctrl+Tab","tab:",title(),"| dialogs:",dlgs()); S(n.h,NPPMSG+28,0,2); time.sleep(.6)
        key(0x22,CTRL); P("Ctrl+PageDown","tab:",title()); S(n.h,NPPMSG+28,0,2); time.sleep(.6)
        key(0x21,CTRL); P("Ctrl+PageUp","tab:",title()); S(n.h,NPPMSG+28,0,2); time.sleep(.6)
        g=GUI(); g.cb=C.sizeof(GUI)
        def menu(): u.GetGUIThreadInfo(n.tid,C.byref(g)); return bool(g.flags&4)
        def shut():
            for i in range(3): u.PostMessageW(g.menu or n.h,0x100,27,1); time.sleep(.12)
            u.PostMessageW(n.h,0x1F,0,0); time.sleep(.2)
        key(0x46,ALT,sys=True); time.sleep(.3); P("Alt+F","in menu:",menu(),"| popup:",[x[1] for x in dlgs()]); shut()
        h=n.focus(); key(0x12,ALT,sys=True,wait=.1); time.sleep(.4); P("Alt tapped","in menu:",menu()); shut(); P("menu closed",not menu(),"focus:",cls(n.focus()))
        S(n.h,NPPMSG+28,0,2); time.sleep(.3); on()
        def close():
            for h in tops(n.p.pid):
                if cls(h)=="#32770" and u.IsWindowVisible(h): u.PostMessageW(h,0x111,2,0)
            time.sleep(.3); u.SetForegroundWindow(n.h); S(n.h,0x6,1,0); time.sleep(.2); on(); time.sleep(.4)
        key(0x46,CTRL); time.sleep(.6); P("Ctrl+F","preview:",shown(),"| dialogs:",[x[0] for x in dlgs()]); close()
        key(0x72); time.sleep(.3); P("F3","preview:",shown(),[x[0] for x in dlgs()]); close()
        key(0x47,CTRL); time.sleep(.4); P("Ctrl+G","preview:",shown(),"| dialogs:",[x[0] for x in dlgs()]); close()
        key(0x4D,CTRL+SH); P("Ctrl+Shift+M toggles","preview:",shown()); key(0x4D,CTRL+SH); P("and back","preview:",shown(),"| focus:",cls(n.focus()))
    if part=="edit":
        t0=n.text(s)
        for name,vk,m in(("Ctrl+D duplicate line",0x44,CTRL),("Ctrl+L delete line",0x4C,CTRL),("Ctrl+U lower case",0x55,CTRL),("Ctrl+Q comment",0x51,CTRL),("Ctrl+V paste",0x56,CTRL),("Ctrl+Z undo",0x5A,CTRL),("Ctrl+Alt+Shift+B bold",0x42,CTRL+ALT+SH),("Ctrl+Alt+Shift+T table",0x54,CTRL+ALT+SH)):
            on(); key(vk,m); P(name,"text unchanged:",n.text(s)==t0,"| preview:",shown(),"|",n.status(0)[:70])
        on(); S(s,2025,S(s,2167,2),0); n.cmd(42010); time.sleep(.4); P("Edit > Duplicate (menu)","preview:",shown(),"| line duplicated:",n.text(s).count("hello world")==2)
        n.cmd(42003); time.sleep(.2); on(); S(s,2160,S(s,2167,2),S(s,2167,2)+5); n.cmd("Bold"); time.sleep(.4); P("Plugins > Bold (menu)","preview:",shown(),"|",repr(n.text(s).split("\r\n")[2]))
        on(); n.cmd("Follow Link"); time.sleep(.4); P("Follow Link (menu)","preview:",shown(),"|",n.status(0)[:60])
        on(); key(0x57,CTRL); time.sleep(.6); P("Ctrl+W","tab:",title(),"| dialogs:",dlgs(),"| tabs:",S(n.h,NPPMSG+7,0,0))
finally: n.close()

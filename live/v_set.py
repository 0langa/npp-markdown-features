import sys; from npp import *
part,port=sys.argv[1],int(sys.argv[2]); d=SP+r"\work\docs%d"%port; shutil.rmtree(d,ignore_errors=True); os.makedirs(d+r"\out",exist_ok=True); P=lambda k_,*a: print(k_.ljust(30),*[x.encode("ascii","backslashreplace").decode() if isinstance(x,str) else x for x in a])
iso(False,"n%d"%port); V=os.environ.get("NMF_VARIANT","new")
def w(name,s,nl="\r\n"): open(d+"\\"+name,"w",encoding="utf-8",newline=nl).write(s); return d+"\\"+name
def host(): return [h for h in kids(n.h) if cls(h)=="NppMarkdownFeaturesWebViewHost" and u.IsWindowVisible(h)]
def dlg(t=3):
    e=time.time()+t
    while time.time()<e:
        D=[h for h in tops(n.p.pid) if cls(h)=="#32770" and u.IsWindowVisible(h)]
        if D: return D[0]
        time.sleep(.05)
cfgf=lambda: json.load(open(n.set+r"\plugins\Config\NppMarkdownFeatures\settings.json"))
u.GetDlgItem.restype=W.HWND; u.GetDlgItem.argtypes=[W.HWND,C.c_int]; u.GetNextDlgTabItem.restype=W.HWND; u.GetNextDlgTabItem.argtypes=[W.HWND,W.HWND,W.BOOL]
def wtext(h): L=S(h,0xE); b=C.create_unicode_buffer(L+1); S(h,0xD,L+1,C.addressof(b)); return b.value
def typetxt(h,t):
    S(h,0xB1,0,-1)  # like a user: select all, then type
    for ch in t: S(h,0x102,ord(ch),1)
def settxt(h,t): b=C.create_unicode_buffer(t); S(h,0xC,0,C.addressof(b))
def combo(h):
    r=[]
    for i in range(S(h,0x146)): b=C.create_unicode_buffer(100); S(h,0x148,i,C.addressof(b)); r.append(b.value)
    return r,S(h,0x147)
n=None
try:
    if part in("dialog","dark"):
        n=Npp(V,port,[w("a.md","# Doc\n\ntext\n")],gui='<GUIConfig name="DarkMode" enable="yes" colorTone="0" />' if part=="dark" else ""); s=n.cur(); n.cmd("Toggle Rendered View"); time.sleep(1.5)
        n.cmd("Settings...",post=True); D=dlg(); time.sleep(.4); g=lambda i: u.GetDlgItem(D,i); P("title",txt(D)); P("startup",combo(g(1001))); P("theme",combo(g(1003))); P("extensions",wtext(g(1002)),"| css",repr(wtext(g(1004))),"| stats",S(g(1006),0xF0),"| path",wtext(g(1007))[-46:])
        P("picture",n.shot(SP+r"\work\settings_%s.png"%part,D)); order=[]; h=None
        for i in range(9): h=u.GetNextDlgTabItem(D,h,False); order.append(u.GetDlgCtrlID(h))
        P("tab order",order); R=W.RECT(); u.GetWindowRect(D,C.byref(R)); P("size",R.right-R.left,R.bottom-R.top)
        if part=="dialog":
            settxt(g(1004),d+r"\nope.css"); u.PostMessageW(D,0x111,1,0); time.sleep(.6); M=[h for h in tops(n.p.pid) if cls(h)=="#32770" and u.IsWindowVisible(h) and h!=D]; P("bad css path",[wtext(x) for x in kids(M[0]) if cls(x)=="Static"] if M else None); u.PostMessageW(M[0],0x111,2,0); time.sleep(.3)
            settxt(g(1004),""); u.PostMessageW(D,0x111,1,0); time.sleep(.8); P("OK without changes","preview still open:",bool(host()),"| saved",cfgf()["markdownView"]["defaultMode"],cfgf()["markdownView"]["lastMode"])
            css=w("my.css","body{background:rgb(1,2,3)!important}"); n.cmd("Settings...",post=True); D=dlg(); time.sleep(.3); P("dialog again",txt(D),[(txt(h),cls(h)) for h in tops(n.p.pid) if u.IsWindowVisible(h)]); settxt(g(1004),css); S(g(1003),0x14E,2); S(g(1001),0x14E,1); S(g(1006),0xF1,0); P("fields",wtext(g(1004))[-10:],S(g(1003),0x147),S(g(1001),0x147),S(g(1006),0xF0)); u.PostMessageW(D,0x111,1,0); time.sleep(1.0); P("after OK",[(txt(h),cls(h),[wtext(x) for x in kids(h) if cls(x)=="Static"][:3]) for h in tops(n.p.pid) if u.IsWindowVisible(h) and h!=n.h]); c=CDP(port,match=lambda t:"0.0.0.1" in t["url"]); P("applied live","bg",c.ev("getComputedStyle(document.body).backgroundColor"),"| preview",bool(host()),"| status",n.status(0),"| saved",{a:cfgf()["markdownView"][a] for a in("defaultMode","lastMode","theme")},cfgf()["statusBar"])
            n.cmd("Settings...",post=True); D=dlg(); time.sleep(.3); settxt(g(1002),".txt"); u.PostMessageW(D,0x111,2,0); time.sleep(.5); P("cancel changes nothing",cfgf()["markdownView"]["extensions"])
            u.PostMessageW(n.h,0x10,0,0); k.WaitForSingleObject(W.HANDLE(n.p.hp),8000); n=Npp(V,port,[d+r"\a.md"],fresh=False); time.sleep(.8); P("restart, startup=source","preview:",bool(host())); f=n.set+r"\plugins\Config\NppMarkdownFeatures\settings.json"
            for mode,last in(("rendered","raw"),("last","rendered"),("last","raw")):
                u.PostMessageW(n.h,0x10,0,0); k.WaitForSingleObject(W.HANDLE(n.p.hp),8000); j=json.load(open(f)); j["markdownView"].update(defaultMode=mode,lastMode=last); json.dump(j,open(f,"w")); n=Npp(V,port,[d+r"\a.md"],fresh=False); time.sleep(1.0); P(f"restart {mode}/{last}","preview:",bool(host()),"| check",bool(u.GetMenuState(S(n.h,NPPMSG+25,0,0),n.cmds["Toggle Rendered View"],0)&8))
    if part=="export":
        os.makedirs(d+r"\img",exist_ok=True); open(d+r"\img\a b.png","wb").write(b"x"); n=Npp(V,port,[w("a.md","# Größe\n\n![i](img/a%20b.png) [n](note.md#x) [top](#größe) [w](https://x.example)\n\n```cpp\nint x;\n```\n")]); s=n.cur()
        def export(target):
            n.cmd("Export HTML...",post=True); D=dlg(5); e=time.time()+8; E=[]
            while time.time()<e and not (E and wtext(E[0])): E=[h for h in kids(D) if cls(h)=="Edit" and u.IsWindowVisible(h)]; time.sleep(.1)
            P("  dialog",txt(D),"| suggested name",[wtext(x) for x in E]); time.sleep(.5); typetxt(E[0],target); time.sleep(.3); got=wtext(E[0]); u.PostMessageW(D,0x111,1,0); e=time.time()+6
            while time.time()<e and not os.path.exists(target): time.sleep(.05)
            if not os.path.exists(target): P("  NOT SAVED, typed name",got,"| folder exists",os.path.isdir(os.path.dirname(target)),"| dialogs",[(txt(h),[wtext(x) for x in kids(h) if cls(x) in("Static","Edit") and wtext(x)][:6]) for h in tops(n.p.pid) if cls(h)=="#32770" and u.IsWindowVisible(h)]); n.shot(SP+r"\work\export_failed.png",D if u.IsWindow(D) else None)
            time.sleep(.3); return open(target,encoding="utf-8").read() if os.path.exists(target) else None
        name=[x for x in n.cmds if "xport" in x]; P("command",name); import re
        for t in(d+r"\a.html",d+r"\out\b.html"):
            h=export(t); P(os.path.basename(t),re.findall(r'(?:src|href)="[^"]*"',h) if h else None,"| base:", "<base" in (h or ""),"| sourcepos:","data-sourcepos" in (h or ""),"| local path in file:",("scratchpad" in (h or "")),"| id:",re.findall(r'<h1[^>]*>',h or "")); P("status",n.status(0)[-60:])
    if part=="saveas":
        n=Npp(V,port,[w("a.md","# Doc\n\ntext\n")]); n.cmd("Toggle Rendered View"); time.sleep(1.2); S(n.h,0x111,41001,0); time.sleep(.6); P("new tab","preview:",bool(host())); n.settext("# New one\r\n\r\nbody\r\n"); b=(d+"\\new.md\0").encode("utf-16-le"); k.WriteProcessMemory(n.ph,n.mem,b,len(b),None); r=S(n.h,NPPMSG+78,0,n.mem); time.sleep(1.0); c=CDP(port,match=lambda t:"0.0.0.1" in t["url"]); P("saved as new.md",r,"preview:",bool(host()),"|",repr(c.ev("document.body.innerText")),"| url",c.ev("location.pathname.split('/').pop()"),"| focus",cls(n.focus()))
        S(n.h,0x111,41003,0); time.sleep(.6); P("closed it","preview:",bool(host()),"|",repr(c.ev("document.body.innerText")))
        S(n.h,NPPMSG+28,0,0); open(d+r"\a.md","w").write("# Changed outside\n"); 
finally:
    if n: n.close()

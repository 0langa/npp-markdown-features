import sys; from npp import *
port=int(sys.argv[1]); iso(False,"n%d"%port); d=SP+r"\work\docs%d"%port; os.makedirs(d,exist_ok=True); P=lambda k_,*a: print(k_.ljust(40),*a)
base="# Doc\r\n\r\nhello world\r\n\r\n[note]: x\r\n"; open(d+r"\a.md","wb").write(base.encode())
n=Npp("new",port,[d+r"\a.md"]); s=n.cur(); tb=[h for h in kids(n.h) if cls(h)=="ToolbarWindow32"][0]
shown=lambda: any(cls(h)=="NppMarkdownFeaturesWebViewHost" and u.IsWindowVisible(h) for h in kids(n.h))
u.SetFocus.argtypes=[W.HWND]; u.SetFocus.restype=W.HWND
def on():
    if not shown(): n.cmd("Toggle Rendered View"); time.sleep(.5)
def dl(): return [txt(h) for h in tops(n.p.pid) if cls(h)=="#32770" and u.IsWindowVisible(h)]
def setfocus(h): me=k.GetCurrentThreadId(); u.AttachThreadInput(me,n.tid,True); u.SetFocus(h); u.AttachThreadInput(me,n.tid,False); time.sleep(.2)
try:
    n.cmd("Toggle Rendered View"); time.sleep(1.3)
    S(n.h,0x111,43001,tb); time.sleep(.5); P("toolbar Find","preview:",shown(),dl()); [u.PostMessageW(h,0x111,2,0) for h in tops(n.p.pid) if cls(h)=="#32770" and u.IsWindowVisible(h)]; time.sleep(.3); on()
    S(s,2025,0,0); S(s,2001,1,n.mem) if False else None; n.settext(base+"x",s); on(); S(n.h,0x111,42003,tb); time.sleep(.3); P("toolbar Undo","preview:",shown(),"| undone:",n.text(s)==base)
    n.cmd("Document Outline"); time.sleep(.8); on(); flt=[h for t in tops(n.p.pid) for h in [t]+kids(t) if cls(h)=="Edit" and cls(u.GetParent(h))=="NppMarkdownFeaturesOutlinePanel"][0]
    setfocus(flt); P("focus in outline filter",cls(n.focus())); t0=n.text(s); S(n.h,0x111,42022|(1<<16),0); time.sleep(.2); P("Ctrl+Q while filter is focused","text unchanged:",n.text(s)==t0,"| preview",shown(),"|",n.status(0)[:60])
    S(n.h,0x111,42005|(1<<16),0); time.sleep(.2); P("Ctrl+V while filter is focused","text unchanged:",n.text(s)==t0,"| preview",shown())
    setfocus(s); time.sleep(.3); P("editor focused from outside -> focus",cls(n.focus())); host=[h for h in kids(n.h) if cls(h)=="NppMarkdownFeaturesWebViewHost"][0]; setfocus(host); time.sleep(.3); P("host focused -> focus",cls(n.focus()))
    S(n.h,NPPMSG+48,0,42010); time.sleep(.3); P("menu command sent by another plugin","preview:",shown(),"| applied:",n.text(s)!=t0)
finally: n.close()

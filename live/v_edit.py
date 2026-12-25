import sys; from npp import *
import npp as _n
part,port=sys.argv[1],int(sys.argv[2])
if part=="paste": _n.NOVIS=True; iso(True,"n%d"%port)
else: iso(False,"n%d"%port)
d=SP+r"\work\docs%d"%port; os.makedirs(d,exist_ok=True); P=lambda k_,*a: print(k_.ljust(34),*a)
CTRL=(0x11,0xA2); ALT=(0x12,0xA4); SH=(0x10,0xA0)
def start(text,name="a.md",enc="utf-8",gui=""):
    open(d+"\\"+name,"w",encoding=enc,newline="\r\n").write(text); return Npp(os.environ.get("NMF_VARIANT","new"),port,[d+"\\"+name],gui=gui)
def key(vk,mods=(),h=None,wait=.3):
    h=h or n.focus(); me=k.GetCurrentThreadId(); u.AttachThreadInput(me,n.tid,True); st=(C.c_ubyte*256)()
    for m in mods: st[m]=0x80
    u.SetKeyboardState(st); u.PostMessageW(h,0x100,vk,1|(u.MapVirtualKeyW(vk,0)<<16)); time.sleep(wait); u.SetKeyboardState((C.c_ubyte*256)()); u.AttachThreadInput(me,n.tid,False)
T=lambda: n.text(s).replace("\r\n","\n")
def put(t,a,b=None): n.settext(t.replace("\n","\r\n"),s); S(s,2175); S(s,2160,a,b if b is not None else a)
def at(t,mark): i=t.index(mark); return len(t[:i].replace("\n","\r\n").encode()), t.replace(mark,"",1)
n=None
try:
    if part=="short":
        n=start("x\n"); s=n.cur(); base="(some words here)\n\nHello World again\n"
        for name,vk,m in(("Ctrl+Alt+Shift+B bold",0x42,CTRL+ALT+SH),("Ctrl+Alt+Shift+I italic",0x49,CTRL+ALT+SH),("Ctrl+Alt+Shift+S strike",0x53,CTRL+ALT+SH),("Ctrl+Alt+C code",0x43,CTRL+ALT),("Ctrl+Alt+Q quote",0x51,CTRL+ALT),("Ctrl+Alt+Shift+C fence",0x43,CTRL+ALT+SH),("Ctrl+Alt+Shift+L link",0x4C,CTRL+ALT+SH),("Ctrl+Shift+X checkbox",0x58,CTRL+SH)):
            put(base,1,5); key(vk,m); P(name,repr(T()) if T()!=base else "TEXT UNCHANGED")
        t="| a | b |\n|--|--|\n| long cell | x |\n"; put(t,3); key(0x54,CTRL+ALT+SH); P("Ctrl+Alt+Shift+T table",repr(T()))
        put("no table\n",3); key(0x54,CTRL+ALT+SH); P("  outside a table",repr(T()),"|",n.status(0)); put("a|b\n",1); key(0x54,CTRL+ALT+SH); P("  one line with a pipe",repr(T()))
        put("text\n",2); key(0x4F,CTRL+SH); P("Ctrl+Shift+O outline",any(cls(h)=="NppMarkdownFeaturesOutlinePanel" and u.IsWindowVisible(h) for t_ in tops(n.p.pid) for h in [t_]+kids(t_)))
    if part=="tab":
        n=start("x\n"); s=n.cur()
        def tab(label,t,shift=False):
            p,t=at(t,"^"); put(t,p); key(9,SH if shift else ()); P(label,repr(T()) if T()!=t else "unchanged","| caret line",S(s,2166,S(s,2008))+1,"col",S(s,2129,S(s,2008))+1,"sel",n.text(s).encode()[S(s,2143):S(s,2145)].decode())
        tab("table: next cell","| a^ | b |\n|---|---|\n| 1 | 2 |\n"); tab("table: last cell adds row","| a | b |\n|---|---|\n| 1 | 2^ |\n"); tab("table: shift+tab","| a | b |\n|---|---|\n| 1 | 2^ |\n",True)
        tab("shell pipe in fence","# D\n\n```sh\ncat log^ | grep x\n```\n"); tab("prose with a pipe","Use a^ | b here.\n"); tab("table in indented code","p\n\n    | a^ | b |\n    |---|---|\n"); tab("list item","- a^\n"); tab("row just typed","| a | b^ |\n")
        tab("table in list item","- | a^ | b |\n  |---|---|\n  | 1 | 2 |\n"); tab("text right above table","intro\n| a^ | b |\n|---|---|\n| 1 | 2 |\n"); tab("table under a list item","- item\n\n  | a^ | b |\n  |---|---|\n  | 1 | 2 |\n"); tab("table in a quote","> | a^ | b |\n> |---|---|\n> | 1 | 2 |\n"); tab("shift+tab from cell 2","| a | b^ |\n|---|---|\n| 1 | 2 |\n",True); tab("umlauts align","| ä^ | b |\n|---|---|\n| größer | 2 |\n"); tab("surplus cell kept","| a^ | b |\n|---|---|\n| 1 | 2 | 3 |\n")
    if part=="enter":
        n=start("x\n"); s=n.cur()
        def ent(label,t):
            p,t=at(t,"^"); put(t,p); key(13); P(label,repr(T()),"| caret",n.text(s).encode()[:S(s,2008)].decode().replace("\r\n","\n").count("\n")+1,S(s,2129,S(s,2008))+1)
        ent("bullet","- a^\n"); ent("task","- [x] a^\n"); ent("ordered","1. a^\n2. b\n3. c\n"); ent("ordered 9 with nested","8. a^\n9. b\n   - n\n\n   para\n"); ent("1. 1. 1. style","1. a^\n1. b\n1. c\n"); ent("empty item ends list","- a\n- ^\n"); ent("diff line in fence","```diff\n- old line^\n```\n"); ent("yaml front matter list","---\ntags:\n- a^\n---\n"); ent("horizontal rule","* * *^\n\nx\n"); ent("quote","> a^\n"); ent("split item","- one ^two\n"); ent("nested ordered","1. a\n   1. x^\n   2. y\n2. b\n"); ent("in indented code","p\n\n    - x^\n")
        S(s,2031,2); put("1. a\n2. b\n",0); n.settext("1. a\n2. b\n",s); S(s,2160,4,4); key(13); P("LF file",repr(n.text(s))); 
    if part=="paste":
        k.GlobalAlloc.restype=C.c_void_p; k.GlobalLock.restype=C.c_void_p; k.GlobalLock.argtypes=[C.c_void_p]; k.GlobalUnlock.argtypes=[C.c_void_p]; u.SetClipboardData.argtypes=[W.UINT,C.c_void_p]; u.OpenClipboard.argtypes=[W.HWND]
        def clip(t):
            b=(t+"\0").encode("utf-16-le"); h=k.GlobalAlloc(2,len(b)); p=k.GlobalLock(h); C.memmove(p,b,len(b)); k.GlobalUnlock(h); assert u.OpenClipboard(None); u.EmptyClipboard(); u.SetClipboardData(13,h); u.CloseClipboard()
        n=start("x\n"); s=n.cur()
        def pas(label,c,t,a,b,menu=False,md=True):
            clip(c); put(t,a,b); (n.cmd(42005) if menu else key(0x56,CTRL)); time.sleep(.15); P(label,repr(T()))
        U_="https://example.com/x"; pas("Ctrl+V url over selection",U_,"click here now\n",6,10); pas("Edit > Paste",U_,"click here now\n",6,10,True); pas("url with trailing newline",U_+"\r\n","click here now\n",6,10); pas("no selection",U_,"click  now\n",6,6); pas("plain text","hello","click here now\n",6,10); pas("two urls",U_+" "+U_,"click here now\n",6,10); pas("selection is a url",U_,"see http://a.example now\n",4,20); pas("selection spans lines",U_,"one\ntwo\n",1,6); pas("in a code fence",U_,"```\ncurl here\n```\n",10,14); pas("mail address","mailto:a@b.example","write me\n",6,8)
finally:
    if n: n.close()

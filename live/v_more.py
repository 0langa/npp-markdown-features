import sys; from npp import *
import npp as _n, threading, http.server, zlib
part,port=sys.argv[1],int(sys.argv[2]); d=SP+r"\work\docs%d"%port; shutil.rmtree(d,ignore_errors=True); os.makedirs(d,exist_ok=True); P=lambda k_,*a: print(k_.ljust(32),*[x.encode("ascii","backslashreplace").decode() if isinstance(x,str) else x for x in a])
if part=="copy": _n.NOVIS=True; iso(True,"n%d"%port)
else: iso(False,"n%d"%port)
V=os.environ.get("NMF_VARIANT","new")
def w(name,s,nl="\r\n"): open(d+"\\"+name,"w",encoding="utf-8",newline=nl).write(s); return d+"\\"+name
def png(rgb=(255,0,0)):
    raw=b"".join(b"\0"+bytes(rgb)*40 for _ in range(30)); ch=lambda t,b: struct.pack(">I",len(b))+t+b+struct.pack(">I",zlib.crc32(t+b)&0xffffffff)
    return b"\x89PNG\r\n\x1a\n"+ch(b"IHDR",struct.pack(">IIBBBBB",40,30,8,2,0,0,0))+ch(b"IDAT",zlib.compress(raw))+ch(b"IEND",b"")
def host(): return [h for h in kids(n.h) if cls(h)=="NppMarkdownFeaturesWebViewHost" and u.IsWindowVisible(h)]
def page(): 
    c=CDP(port,match=lambda t:"0.0.0.1" in t["url"])
    e=time.time()+15
    while time.time()<e and c.ev("document.readyState")!="complete": time.sleep(.03)
    return c
n=None
try:
    if part=="big":
        text="# Big\n\n"+"".join(f"Paragraph {i} with **bold** text and `code` and a [link](x.md)\n\n" for i in range(24000))+"LAST\n"; n=Npp(V,port,[w("s.md","# Small\n"),w("a.md",text)]); s=n.cur(); P("source size",len(text)//1024,"KB"); t=time.time(); n.cmd("Toggle Rendered View"); t1=time.time()-t; c=page(); 
        while not (c.ev("document.body.innerText.trim().slice(-4)")=="LAST"): time.sleep(.05)
        P("shown after","%.2f s"%(time.time()-t),"| UI blocked %.2f s"%t1,"| html KB",c.ev("Math.round(document.documentElement.outerHTML.length/1024)")); t=time.time(); S(n.h,0x111,41006,0); S(n.h,NPPMSG+28,0,0); time.sleep(.5); P("small file",c.ev("document.querySelector('h1').innerText")); t=time.time(); S(n.h,NPPMSG+28,0,1); P("back, UI blocked","%.2f s"%(time.time()-t)); n.cmd("Toggle Rendered View"); S(s,2025,30,0); t=time.time(); S(s,2006); time.sleep(.4); t=time.time(); time.sleep(.0); S(s,2006); P("idle update blocks","%.3f s"%(time.time()-t))
    if part=="net":
        hits=[]
        class H(http.server.BaseHTTPRequestHandler):
            def do_GET(s): hits.append(s.path); s.send_response(200); s.send_header("Content-Type","image/png"); s.end_headers(); s.wfile.write(png())
            def log_message(s,*a): pass
        srv=http.server.ThreadingHTTPServer(("0.0.0.0",port+100),H); threading.Thread(target=srv.serve_forever,daemon=True).start(); q=socket.socket(socket.AF_INET,socket.SOCK_DGRAM); q.connect(("192.0.2.1",9)); lan=q.getsockname()[0]
        n=Npp(V,port,[w("a.md",f"# N\n\n![l](http://localhost:{port+100}/l.png) ![i](http://127.0.0.1:{port+100}/i.png) ![lan](http://{lan}:{port+100}/lan.png)\n\n![d](data:image/png;base64,{base64.b64encode(png()).decode()}) ![gh](https://raw.githubusercontent.com/github/explore/main/topics/markdown/markdown.png)\n")]); n.cmd("Toggle Rendered View"); c=page(); time.sleep(5); P("images",c.ev("[...document.images].map(i=>[i.alt,i.complete,i.naturalWidth])")); P("server saw",hits)
    if part=="css":
        os.makedirs(d+r"\theme",exist_ok=True); open(d+r"\theme\bg.png","wb").write(png()); shutil.copy(r"C:\Windows\Fonts\consola.ttf",d+r"\theme\f.ttf"); css=w("theme\\t.css","@import url('more.css');\n@font-face{font-family:T1;src:url(f.ttf)}\nbody{background-image:url(bg.png);font-family:T1}\n"); w("theme\\more.css","h1{color:rgb(9,8,7)}")
        n=Npp(V,port,[w("a.md","# C\n\ntext\n")],cfg={"schemaVersion":1,"markdownView":{"customCss":css}}); n.cmd("Toggle Rendered View"); c=page(); time.sleep(.8); P("resources",c.ev("performance.getEntriesByType('resource').map(r=>[r.name.split('/').pop(),r.responseStatus])")); P("h1 color",c.ev("getComputedStyle(document.querySelector('h1')).color"),"| font loaded",c.ev("[...document.fonts].map(f=>f.status)"))
    if part=="outline":
        n=Npp(V,port,[w("a.md","# Doc\n\n"+"".join(f"## S{i}\n\n"+"text\n\n"*12 for i in range(90)))]); s=n.cur(); n.cmd("Document Outline"); time.sleep(.8); tv=[h for t in tops(n.p.pid) for h in [t]+kids(t) if cls(h)=="SysTreeView32" and u.GetDlgCtrlID(h)>=0 and "NppMarkdownFeaturesOutlinePanel" in (cls(u.GetParent(h)),)]; P("tree",len(tv),"items",S(tv[0],0x1105)); 
        def nth(i):
            it=S(tv[0],0x110A,0); it=S(tv[0],0x110A,4,it)
            for _ in range(i): it=S(tv[0],0x110A,1,it)
            return it
        def dbl(i): S(tv[0],0x110B,9,nth(i)); u.PostMessageW(tv[0],0x100,13,1|(0x1c<<16)); time.sleep(.7)
        S(tv[0],0x110B,5,nth(40)); fv=lambda: S(tv[0],0x110A,5)==nth(40); r0=u.MoveWindow; time.sleep(.2); a0=fv(); S(s,2025,0,0); S(s,2160,S(s,2136,4),S(s,2136,4)); u.PostMessageW(s,0x100,13,1|(0x1c<<16)); time.sleep(1.0); P("panel scroll after a new line","before",a0,"after",fv()); S(s,2160,S(s,2136,2),S(s,2136,2)); u.PostMessageW(s,0x102,ord("X"),1); time.sleep(1.0); P("panel scroll after heading edit",fv(),"| items",S(tv[0],0x1105))
        dbl(10); L=S(s,2221,S(s,2152)); P("source: jump to",n.text().split("\r\n")[L],"| focus",cls(n.focus())); n.cmd("Toggle Rendered View"); c=page(); time.sleep(.6); top=lambda: c.ev("(()=>{const h=[...document.querySelectorAll('h2')].map(x=>[x.innerText,Math.round(x.getBoundingClientRect().top)]).filter(x=>x[1]>=-2); return h[0]})()"); P("preview opens at",top()); dbl(3); P("preview: jump to",top(),"| focus",cls(n.focus())); time.sleep(.5); n.cmd("Toggle Rendered View"); time.sleep(.4); P("back in source at",n.text().split("\r\n")[S(s,2221,S(s,2152))]); n.shot(SP+r"\work\outline.png")
    if part=="undo":
        t="# T\n\ntext *a*\n\n* one\n* two\n\n\n\n| a | b |\n|--|--|\n| 1 | 2 |\n\nlast line\n\n## H\nx\n"; n=Npp(V,port,[w("a.md",t)]); s=n.cur(); L=lambda i: S(s,2167,i); 
        S(s,2043,13,20); S(s,2043,2,20); S(s,2025,L(13)+4,0); before=n.text(); n.cmd("Format Document"); time.sleep(.3); P("formatted",repr(n.text().replace("\r\n","\n"))); P("caret line/col",S(s,2166,S(s,2008)),S(s,2008)-S(s,2167,S(s,2166,S(s,2008))),repr(n.text().encode()[S(s,2008):][:8].decode()),"| bookmarks at",[i for i in range(S(s,2154)) if S(s,2046,i)&(1<<20)]); S(s,2176); P("one undo restores",n.text()==before)
        S(s,2025,L(2)+2,0); a=n.text(); n.cmd("Insert/Update TOC"); time.sleep(.2); b=n.text(); n.cmd("Insert/Update TOC"); time.sleep(.2); P("toc again unchanged",n.text()==b,"|",n.status(0)); S(s,2176); P("undo",n.text()==a)
        n.settext("a\r\nb",s); S(s,2175); n.cmd("Format Document"); time.sleep(.2); P("no final newline",repr(n.text())); n.settext("a\r\n\r\n\r\n\r\n",s); n.cmd("Format Document"); time.sleep(.2); P("many final newlines",repr(n.text())); n.settext("a\r\n",s); n.cmd("Format Document"); time.sleep(.2); P("already clean",repr(n.text()),n.status(0)); n.settext("",s); n.cmd("Format Document"); time.sleep(.2); P("empty file",repr(n.text()),n.status(0)); n.cmd("Insert/Update TOC"); time.sleep(.2); P("toc in empty file",repr(n.text()))
    if part=="print":
        n=Npp(V,port,[w("a.md","# Print me\n\ntext\n")]); n.cmd([x for x in n.cmds if x.startswith("Print") and x not in("Print...","Print Now")][-1]); time.sleep(3.5); P("print from source","preview:",bool(host()),"| targets",[x for x in targets(port)]); 
    if part=="copy":
        n=Npp(V,port,[w("a.md","# T\n\n**ü** x\n")]); s=n.cur(); n.cmd("Copy as HTML"); time.sleep(.4); u.OpenClipboard.argtypes=[W.HWND]; k.GlobalLock.restype=C.c_void_p; k.GlobalLock.argtypes=[C.c_void_p]; u.GetClipboardData.restype=C.c_void_p; u.OpenClipboard(None); f=u.RegisterClipboardFormatW("HTML Format"); h=u.GetClipboardData(f); P("html",repr(C.string_at(k.GlobalLock(h)).decode("utf-8"))[-190:] if h else None); h=u.GetClipboardData(13); P("text",repr(C.wstring_at(k.GlobalLock(h))) if h else None); u.CloseClipboard()
    if part=="apply":
        # random edits through the real editor: after "format" the text must equal the expected result, one undo must restore it
        import random; random.seed(port); n=Npp(V,port,[w("a.md","x\n")]); s=n.cur(); bad=0; und=0; N=0; idem=0
        pieces=["# H","## H2  ","text  ","text","","","","* a","+ b","- c","1. x","1. y","| a | b |","|--|--|","| 1 | 2 |","```","code   ","> q","   - n","\t- t","***","<div>","</div>"]
        t0=time.time()
        while time.time()-t0<40:
            N+=1; eol=random.choice(["\r\n","\n"]); S(s,2031,0 if eol=="\r\n" else 2); src=eol.join(random.choice(pieces) for _ in range(random.randint(1,25))); n.settext(src,s); S(s,2175); S(s,2025,random.randint(0,len(src)),0); c=random.choice(["Format Document","Insert/Update TOC","Renumber List","Format Document"]); n.cmd(c); r=n.text(s); 
            if c=="Format Document": n.cmd(c); idem+=n.text(s)!=r; S(s,2176) if n.text(s)!=r else None
            if eol=="\r\n" and r.replace("\r\n","").count("\n") or eol=="\n" and "\r" in r: bad+=1; P("mixed line ends",repr(src),repr(r))
            if c=="Insert/Update TOC" and [x for x in r.split(eol) if not x.startswith(("<!-- toc","<!-- /toc")) and "](#" not in x]!=src.split(eol): bad+=1; P("toc lost text",repr(src),repr(r))
            if r!=src: S(s,2176); 
            if n.text(s)!=src: und+=1; P("undo differs",c,repr(src),repr(n.text(s))) if und<3 else None
        P("random edits",N,"| wrong",bad,"| undo wrong",und,"| second format changed",idem)
finally:
    if n: n.close()

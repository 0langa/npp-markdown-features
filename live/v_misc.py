import sys; from npp import *
part,port=sys.argv[1],int(sys.argv[2]); d=SP+r"\work\docs%d"%port; shutil.rmtree(d,ignore_errors=True); os.makedirs(d,exist_ok=True); P=lambda k_,*a: print(k_.ljust(34),*[x.encode("ascii","backslashreplace").decode() if isinstance(x,str) else x for x in a])
if part=="nowv": os.environ["WEBVIEW2_BROWSER_EXECUTABLE_FOLDER"]=d+r"\no-such-runtime"
iso(False,"n%d"%port); V=os.environ.get("NMF_VARIANT","new")
def w(name,s,enc="utf-8",nl="\r\n"): open(d+"\\"+name,"w",encoding=enc,newline=nl).write(s); return d+"\\"+name
def host(): return [h for h in kids(n.h) if cls(h)=="NppMarkdownFeaturesWebViewHost" and u.IsWindowVisible(h)]
def dlgs(): return [h for h in tops(n.p.pid) if cls(h)=="#32770" and u.IsWindowVisible(h)]
def dtext(h): return [txt(x)[:300] for x in kids(h) if cls(x)=="Static" and txt(x)]
n=None
try:
    if part=="nowv":
        n=Npp(V,port,[w("a.md","# Doc\n\ntext\n")]); s=n.cur(); b0=n.bars(s)
        for i in range(2):
            n.cmd("Toggle Rendered View",post=True); time.sleep(1.5); D=dlgs(); P("message",dtext(D[0]) if D else None); P("overlay while message is open",bool(host()),"| toolbar/menu check:",bool(u.GetMenuState(S(n.h,NPPMSG+25,0,0),n.cmds["Toggle Rendered View"],0)&8))
            for h in D: u.PostMessageW(h,0x111,2,0)
            time.sleep(.5); P("after OK","overlay",bool(host()),"| bars back:",n.bars(s)==b0,"| focus",cls(n.focus()))
        f=n.set+r"\plugins\Config\NppMarkdownFeatures\settings.json"; P("saved",json.load(open(f))["markdownView"] if os.path.exists(f) else "nothing")
    if part=="status":
        long="# "+"A rather long top heading for the document"+"\n\n## Second level heading that is long too\n\n"+"one two three "*60+"\n\n## Other\n\nx\n"
        n=Npp(V,port,[w("t.txt","plain"),w("a.md",long)]); s=n.cur(); time.sleep(.7); P("caret at top",n.status(0)); S(s,2024,4,0); time.sleep(.7); P("in section",n.status(0)); P("other fields",[n.status(i) for i in range(1,6)])
        S(s,2160,S(s,2167,4),S(s,2167,4)+13); time.sleep(.7); P("selection",n.status(0)); L=[]
        for i in range(12): S(s,2025,S(s,2167,4)+i); L.append(n.status(0)[:22]); time.sleep(.06)
        P("while moving the caret",sorted(set(L))); n.shot(SP+r"\work\status.png")
        n.cmd("Check Links"); m=n.status(0); time.sleep(3); m2=n.status(0); time.sleep(2.8); P("message / +3 s / +5.8 s",m," / ",m2[:30]," / ",n.status(0)[:30])
        S(n.h,NPPMSG+28,0,0); time.sleep(.8); P("txt file",n.status(0)); S(n.h,NPPMSG+28,0,1); time.sleep(.8); P("back to md",n.status(0)[:40])
        n.settext("word\r\n",s); time.sleep(.6); P("one word",n.status(0)); n.settext("",s); time.sleep(.6); P("empty",n.status(0))
    if part=="statsoff":
        n=Npp(V,port,[w("a.md","# D\n\nx y\n")],cfg={"schemaVersion":1,"statusBar":{"stats":False}}); s=n.cur(); time.sleep(.8); P("stats off",n.status(0)); n.cmd("Check Links"); P("message",n.status(0)); time.sleep(5.8); P("after message",n.status(0))
    if part=="ansi":
        CTRL=(0x11,0xA2); 
        def raw(h=None): L=S(s,2006); g=C.create_string_buffer(L+1); S(s,2182,L+1,n.mem); k.ReadProcessMemory(n.ph,n.mem,g,L+1,None); return g.raw[:L].decode("cp1252")
        def put(x): b=x.replace("\n","\r\n").encode("cp1252")+b"\0"; k.WriteProcessMemory(n.ph,n.mem,b,len(b),None); S(s,2181,0,n.mem)
        n=Npp(V,port,[w("a.md","# Größe\n\nEin Wort für dich. [l](#größe)\n\n## Über\n",enc="cp1252")]); s=n.cur(); time.sleep(.8); P("code page",S(s,2137),n.status(0)); S(s,2160,S(s,2167,2),S(s,2136,2)); time.sleep(.6); P("selection",n.status(0)); n.cmd("Check Links"); P("links",n.status(0)); S(s,2024,1,0); n.cmd("Insert/Update TOC"); time.sleep(.3); P("toc",repr(raw())); n.cmd("Toggle Rendered View"); c=CDP(port,match=lambda t:"0.0.0.1" in t["url"]); time.sleep(.6); P("preview",repr(c.ev("document.body.innerText"))); n.cmd("Toggle Rendered View"); time.sleep(.3)
        put("| ä | größer |\n|---|---|\n| ü | x |\n"); S(s,2025,3,0); 
        for i in range(3): u.PostMessageW(s,0x100,9,1); time.sleep(.25); P("Tab %d"%(i+1),repr(raw()),"caret",S(s,2166,S(s,2008))+1,S(s,2129,S(s,2008))+1)
        put("schöne Grüße hier\n"); S(s,2160,7,12); n.cmd("Bold"); time.sleep(.2); P("bold",repr(raw()),"sel",S(s,2143),S(s,2145)); S(s,2160,7,16); n.cmd("Bold"); time.sleep(.2); P("unbold",repr(raw()),"sel",S(s,2143),S(s,2145)); S(s,2160,0,6); n.cmd("Insert Link"); time.sleep(.2); P("link",repr(raw()),"caret",S(s,2008))
        put("* ä\n\n\n\n# Überschrift\ntext  \n"); n.cmd("Format Document"); time.sleep(.2); P("format",repr(raw())); put("[x](größe.md)\n"); S(s,2025,2,0); n.cmd("Follow Link"); time.sleep(.2); P("follow",n.status(0)[-40:]); n.cmd("Check Links"); time.sleep(.5); P("report tab",n.text().split("\r\n")[-2] if "issue" in n.text() else n.text())
    if part=="exc":
        n=Npp(V,port,[w("a.md","# Doc\n\n[broken](foo%FC.md) [ok](#doc) [b](nope.md)\n\n![x](//198.51.100.9/s/x.png) \\\\\\\\198.51.100.9\n")]); t0=time.time(); n.cmd("Check Links",post=True); time.sleep(1.2); P("dialogs",[dtext(h) for h in dlgs()]); P("report",n.text().replace("\r\n","\n"))
    if part=="perf":
        doc="# Doc\n\n"+"".join(f"## Section number {i}\n\nSome text body for this section with words.\n\n" for i in range(1500)); f=w("a.md",doc); n=Npp(V,port,[f]); s=n.cur(); S(s,2024,1,0)
        def tm(label,fn): t=time.time(); fn(); P(label,"%.3f s"%(time.time()-t))
        tm("insert TOC (1500 headings)",lambda: n.cmd("Insert/Update TOC")); tm("check links",lambda: n.cmd("Check Links")); P("status",n.status(0)); tm("format document",lambda: n.cmd("Format Document")); P("status",n.status(0)); S(s,2025,S(s,2167,9),0); put=None
        n.settext("1. a\r\n"*3000,s); S(s,2025,4,0); t=time.time(); u.PostMessageW(n.focus(),0x100,13,1|(0x1c<<16)); S(s,2006); time.sleep(.02); S(s,2006); P("enter in a 3000 item list","%.3f s"%(time.time()-t),"lines",S(s,2154)); S(s,2160,0,3); t=time.time(); n.cmd("Renumber List"); P("renumber 3000 items","%.3f s"%(time.time()-t))
finally:
    if n: n.close()

import sys; from npp import *
test,port,variant=sys.argv[1],int(sys.argv[2]),sys.argv[3]; iso(False,"n%d"%port); d=SP+r"\work\docs%d"%port; os.makedirs(d,exist_ok=True)
def w(n,s,nl="\r\n"): open(d+"\\"+n,"w",newline=nl,encoding="utf-8").write(s); return d+"\\"+n
P=lambda *a: print(f"[{test}/{variant}]",*a)
long="# Long doc\n\n"+"\n\n".join(f"Paragraph {i} "+"with some more words so the line wraps in the editor when word wrap is on and the window is not very wide "*(1+i%3) for i in range(200))+"\n"
FV=lambda n: S(n.cur(),2221,S(n.cur(),2152))
n=None
def ready(mark):
    c=CDP(port); e=time.time()+15
    while time.time()<e and not c.ev('document.readyState=="complete" && document.body.innerText.includes(%s)'%json.dumps(mark)): time.sleep(.1)
    time.sleep(.6); return c
try:
    if test=="bars":
        a=w("a.md",long); b=w("b.txt","plain\n"*300); n=Npp(variant,port,[b,a]); s=n.cur()
        P("raw view, scrollbar styles:",n.bars(s)); n.cmd("Toggle Rendered View"); time.sleep(2.5)
        c=CDP(port); P("preview on:",n.bars(s),"| preview has own scrollbar:",c.ev("document.documentElement.scrollHeight>innerHeight && innerWidth>document.documentElement.clientWidth")); P(n.shot(d+r"\on.png"))
        n.cmd("Toggle Rendered View"); time.sleep(.6); P("preview off:",n.bars(s))
        n.cmd("Toggle Rendered View"); time.sleep(.6); P("on again:",n.bars(s)); S(n.h,NPPMSG+28,0,0); time.sleep(.6); P("switched to b.txt:",n.bars(n.cur()),n.text()[:5]); S(n.h,NPPMSG+28,0,1); time.sleep(.8); P("back to a.md:",n.bars(n.cur()))
        S(n.h,0x111,10001,0); time.sleep(1.2); P("moved a.md to 2nd view: main",n.bars(n.sci[0]),"second",n.bars(n.sci[1]),"current is second:",n.cur()==n.sci[1]); n.cmd("Toggle Rendered View"); time.sleep(.6); P("toggled off in 2nd view: main",n.bars(n.sci[0]),"second",n.bars(n.sci[1]))
    if test=="wrap":
        a=w("a.md",long); n=Npp(variant,port,[a]); s=n.cur(); S(n.h,0x111,44022,0); time.sleep(.6); P("wrap mode",S(s,2269))
        for L in(120,250): 
            S(s,2168,0,S(s,2220,L)-S(s,2152)); time.sleep(.3); b0=FV(n); n.cmd("Toggle Rendered View"); ready("Paragraph 5"); n.cmd("Toggle Rendered View"); time.sleep(.5); P(f"first visible doc line before {b0} after round trip {FV(n)}")
    if test=="quick":
        a=w("a.md",long); n=Npp(variant,port,[a]); s=n.cur()
        def go(L): S(s,2168,0,S(s,2220,L)-S(s,2152)); time.sleep(.3); return FV(n)
        b0=go(150); n.cmd("Toggle Rendered View"); time.sleep(float(sys.argv[4])); n.cmd("Toggle Rendered View"); time.sleep(.5); P(f"FIRST toggle, back after {sys.argv[4]}s: line before {b0} -> after {FV(n)}")
        n.cmd("Toggle Rendered View"); ready("Paragraph 5"); n.cmd("Toggle Rendered View"); time.sleep(.5)
        b0=go(300); n.cmd("Toggle Rendered View"); n.cmd("Toggle Rendered View"); time.sleep(.5); P(f"warm preview, immediate toggle back: line before {b0} -> after {FV(n)}")
    if test=="typing":
        a=w("a.md","# Doc\n\nhello world\n"); n=Npp(variant,port,[a]); s=n.cur(); S(s,2025,9,0); n.cmd("Toggle Rendered View"); time.sleep(2.5)
        f=n.focus(); P("preview on. keyboard focus is in:",cls(f) if f else None,"(the hidden editor)" if f==s else ""); t0=n.text()
        for ch in "oops ": u.PostMessageW(f,0x102,ord(ch),0)
        time.sleep(.5); c=CDP(port); P("document changed:",n.text()!=t0,"| modified flag:",S(s,2159),"| text now:",repr(n.text()[:40])); P("preview still shows:",repr(c.ev("document.body.innerText")))
        u.PostMessageW(f,0x100,0x2E,0); time.sleep(.3); P("after Delete key:",repr(n.text()[:40]))
    if test=="toc":
        a=w("a.md","# Doc\n\n## One\n\ntext\n\n## Two\n\nend\n"); n=Npp(variant,port,[a]); s=n.cur(); S(s,2024,1,0); L=[]
        L.append(repr(n.text()[-12:]))
        n.cmd("Insert/Update TOC"); time.sleep(.3); L.append(repr(n.text()[-12:]))
        for i in range(3):
            S(s,2025,S(s,2167,9)); t=n.text().replace("## Two","## Two%d"%i) ; n.settext(t); n.cmd("Insert/Update TOC"); time.sleep(.3); L.append(repr(n.text()[-16:]))
        P("tail of file before / after 1st insert / after 3 heading edits + updates:"); [P("   ",x) for x in L]
    if test=="startup":
        a=w("a.md",long); n=Npp(variant,port,[a],cfg={"schemaVersion":1,"markdownView":{"defaultMode":"raw"}}); f=n.set+r"\plugins\Config\NppMarkdownFeatures\settings.json"
        n.cmd("Toggle Rendered View"); time.sleep(2); P("setting 'defaultMode' was raw; after pressing the toggle once the file says:",json.load(open(f))["markdownView"]["defaultMode"])
        n.cmd("Settings...",post=True); time.sleep(1); D=[h for h in tops(n.p.pid) if cls(h)=="NppMarkdownFeaturesSettingsDialog"][0]; cb=[h for h in kids(D) if cls(h)=="ComboBox"][0]; P("settings dialog shows default mode index",S(cb,0x147),"(0=raw) while preview is on"); P(n.shot(d+r"\settings.png",D)); P("children with WS_TABSTOP:",sum(1 for h in kids(D) if n.style(h)&0x10000),"of",len(kids(D)))
        u.PostMessageW(D,0x111,1,0); time.sleep(.8); host=[h for h in kids(n.h) if cls(h)=="NppMarkdownFeaturesWebViewHost"]; P("pressed OK without changing anything -> preview visible:",bool(host and u.IsWindowVisible(host[0])))
    if test=="outline":
        a=w("a.md","---\ntitle: My doc\nauthor: me\n---\n\n# Real heading\n\ntext\n\n## Sub\n\nmore\n"); n=Npp(variant,port,[a]); n.cmd("Document Outline"); time.sleep(1.2); P(n.shot(d+r"\outline.png")); S(n.cur(),2024,7,0); time.sleep(.8); P("status text:",n.status(5).encode("ascii","replace"))
    if test=="exc":
        a=w("a.md","# Doc\n\n[broken](foo%FC.md)\n"); n=Npp(variant,port,[a]); n.cmd("Check Links",post=True); time.sleep(1.5); P("dialogs:",[(txt(h),[txt(x)[:300] for x in kids(h) if cls(x)=="Static"]) for h in tops(n.p.pid) if cls(h)=="#32770" and u.IsWindowVisible(h)])
finally:
    if n: n.close()

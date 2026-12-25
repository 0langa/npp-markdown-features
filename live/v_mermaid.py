import sys; from npp import *
part,port=sys.argv[1],int(sys.argv[2]); iso(False,"n%d"%port); d=SP+r"\work\docs%d"%port; shutil.rmtree(d,ignore_errors=True); os.makedirs(d,exist_ok=True)
P=lambda k_,*a: print(k_.ljust(30),*[x.encode("ascii","backslashreplace").decode() if isinstance(x,str) else x for x in a])
def w(n,s): open(d+"\\"+n,"w",encoding="utf-8",newline="\r\n").write(s); return d+"\\"+n
def f(body): return "```mermaid\n"+body.strip("\n")+"\n```\n\n"
D={
"flowchart":"flowchart TD\n  A[Start] --> B{Choice}\n  B -->|yes| C[Do it]\n  B -->|no| D[(Store)]\n  subgraph S\n    C --> E\n  end\n  classDef hot fill:#f96\n  class C hot",
"sequence":"sequenceDiagram\n  Alice->>Bob: Hi\n  Bob-->>Alice: Hello",
"class":"classDiagram\n  Animal <|-- Duck\n  Animal : +int age",
"state":"stateDiagram-v2\n  [*] --> Idle\n  Idle --> Busy : go",
"er":"erDiagram\n  CUSTOMER ||--o{ ORDER : places",
"gantt":"gantt\n  title Plan\n  dateFormat YYYY-MM-DD\n  section A\n  Task :a1, 2026-01-01, 30d",
"pie":"pie title Pets\n  \"Dogs\" : 38\n  \"Cats\" : 20",
"gitGraph":"gitGraph\n  commit\n  branch dev\n  commit\n  checkout main\n  merge dev",
"journey":"journey\n  title Day\n  section Go\n    Work: 5: Me",
"mindmap":"mindmap\n  root((mind))\n    Origins\n    Uses\n      Tools",
"timeline":"timeline\n  title T\n  2002 : A\n  2004 : B : C",
"quadrant":"quadrantChart\n  title Q\n  x-axis Low --> High\n  y-axis Low --> High\n  P: [0.3, 0.6]",
"requirement":"requirementDiagram\n  requirement r1 {\n  id: 1\n  text: t\n  risk: high\n  verifymethod: test\n  }",
"xychart":"xychart-beta\n  title X\n  x-axis [a, b, c]\n  y-axis 0 --> 10\n  bar [3, 6, 9]",
"sankey":"sankey-beta\n\nA,B,10\nB,C,5",
"block":"block-beta\n  columns 3\n  a b c\n  d[\"wide\"]:2 e\n  a --> e",
"packet":"packet-beta\n0-15: \"Source\"\n16-31: \"Dest\"",
"kanban":"kanban\n  Todo\n    [Write]\n  Done\n    [Ship]",
"architecture":"architecture-beta\n  group api(cloud)[API]\n  service db(database)[DB] in api\n  service s(server)[S] in api\n  db:L -- R:s",
"c4":"C4Context\n  title Sys\n  Person(a, \"A\")\n  System(b, \"B\")\n  Rel(a, b, \"Uses\")",
"radar":"radar-beta\n  axis a[\"A\"], b[\"B\"], c[\"C\"]\n  curve x{1,2,3}",
}

V=os.environ.get("NMF_VARIANT","new"); n=None
DONE="document.readyState=='complete' && !!window.nmfPreview && (!document.querySelector('.language-mermaid,.nmf-mermaid') || (!!window.mermaid && document.querySelectorAll('.nmf-mermaid').length+%d>=%d))"
def page(name,total,bad=0,t=20):
    e=time.time()+t
    while time.time()<e:
        try:
            c=CDP(port,timeout=3,match=lambda x:"0.0.0.1" in x["url"] and name in x["url"])
            if c.ev(DONE%(bad,total)): return c
        except Exception: pass
        time.sleep(.05)
    raise RuntimeError("not drawn")
try:
    if part=="kinds":
        n=Npp(V,port,[w("a.md","# D\n\n"+"".join(f"## {k_}\n\n"+f(b) for k_,b in D.items()))]); t=time.time(); n.cmd("Toggle Rendered View"); c=page("/a.md",len(D)); P("all drawn after","%.1f s"%(time.time()-t))
        r=c.ev("[...document.querySelectorAll('h2')].map(h=>{const e=h.nextElementSibling; const s=e&&e.querySelector('svg'); const b=s&&s.getBoundingClientRect(); return [h.textContent, s?'svg '+Math.round(b.width)+'x'+Math.round(b.height)+' pos='+e.dataset.sourcepos:'RAW CODE']})")
        for x in r: P("  "+x[0],x[1])
        P("leftovers in body",c.ev("[...document.body.children].filter(e=>/^d?nmf-mermaid/.test(e.id)).length")); h=c.ev("document.documentElement.scrollHeight"); c.shot(SP+r"\work\mer_all.png",captureBeyondViewport=True,clip={"x":0,"y":0,"width":1400,"height":min(h,12000),"scale":.45}); c.ev("[...document.querySelectorAll('h2')].find(h=>h.textContent=='block').scrollIntoView()"); time.sleep(.3); n.shot(SP+r"\work\mer_block.png")
    if part=="error":
        n=Npp(V,port,[w("a.md","# D\n\n"+f("flowchart TD\n  A -->")+"After.\n\n"+f("nonsense here")+f(D["pie"])+"Last line.\n"),w("b.md","# Plain\n\n```cpp\nint x;\n```\n")]); S(n.h,NPPMSG+28,0,0); n.cmd("Toggle Rendered View"); c=page("/a.md",3,2); time.sleep(.8)
        P("broken ones stay code",c.ev("[...document.querySelectorAll('pre code')].map(e=>e.innerText.trim())")); P("body ends with",c.ev("[...document.body.children].slice(-3).map(e=>e.tagName+'#'+e.id+' '+e.className)")); S(n.h,NPPMSG+28,0,1); time.sleep(.7); c=page("/b.md",0); P("file without diagrams","library loaded:",c.ev("!!window.mermaid"),"| highlighted:",c.ev("document.querySelectorAll('.hljs-type').length"))
    if part=="scroll":
        body="# D\n\n"+f(D["flowchart"])+f(D["sequence"])+f(D["class"])+"\n\n".join(f"Line {i}" for i in range(400))+"\n\n"+f(D["pie"])+"\n".join("x%d\n"%i for i in range(60)); n=Npp(V,port,[w("a.md",body)]); s=n.cur(); L=body.split("\n").index("Line 200"); FV=lambda: S(s,2221,S(s,2152)); T=[]
        for wait in(2.5,.05,.12,.3,1.2):
            S(s,2168,0,-99999); S(s,2168,0,L); b=FV(); n.cmd("Toggle Rendered View"); time.sleep(wait); n.cmd("Toggle Rendered View"); time.sleep(.2); T.append((wait,b==FV()))
        P("same line after toggling (s)",T); n.cmd("Toggle Rendered View"); c=page("/a.md",4); time.sleep(.5); top=lambda: c.ev("document.elementFromPoint(400,14).textContent.trim().slice(0,12)"); P("page top",top(),"| editor line",L+1); y=c.ev("scrollY"); R=[]
        for i in range(4):
            n.settext(n.text(s).replace("x0","x0a",1),s); t=time.time(); n.cmd(41006)
            while not c.ev("document.body.innerText.includes('x0%s')"%("a"*(i+1))) or not c.ev(DONE%(0,4)): time.sleep(.01)
            R.append(round(time.time()-t,2)); time.sleep(.35)
        P("4 saves, drawn after (s)",R,"| moved by",round(c.ev("scrollY")-y,1),"px | top",top()); c.ev("scrollTo(0,100)"); time.sleep(.4); y=c.ev("scrollY"); n.cmd(41006); n.settext(n.text(s)+"z",s); n.cmd(41006); time.sleep(1.2); P("inside the diagrams, after save",y,c.ev("scrollY"))
    if part=="print":
        n=Npp(V,port,[w("a.md","# Print\n\n"+"".join(f(b) for b in list(D.values())[:8]))]); t=time.time(); n.cmd("Print Rendered View..."); seen=None; e=time.time()+15
        while time.time()<e:
            x=[u_ for k_,u_ in targets(port)]
            if any("edge://print" in u_ for u_ in x): seen=time.time()-t; break
            time.sleep(.02)
        c=CDP(port,match=lambda t:"0.0.0.1" in t["url"]); P("print dialog after","%.1f s"%seen if seen else None,"| diagrams drawn by then",c.ev("document.querySelectorAll('.nmf-mermaid svg').length"),"of 8")
        time.sleep(1); P("dialogs opened",sum("edge://print" in u_ for k_,u_ in targets(port)))
    if part=="theme":
        for th in("light","dark"):
            n=Npp(V,port,[w("a.md","# T\n\n"+f("flowchart LR\n  A[\"<img src=x onerror=alert(1)> hi\"] --> B\n  click B href \"https://example.com/x\""))],cfg={"schemaVersion":1,"markdownView":{"theme":th}},fresh=True); n.cmd("Toggle Rendered View"); c=page("/a.md",1); time.sleep(.4); P(th,"page",c.ev("getComputedStyle(document.body).backgroundColor"),"| node fill",c.ev("getComputedStyle(document.querySelector('.nmf-mermaid .node rect, .nmf-mermaid .node path')).fill"),"| img in label:",c.ev("document.querySelectorAll('.nmf-mermaid img').length"),"onerror kept:",c.ev("document.querySelector('.nmf-mermaid').innerHTML.includes('onerror')")); c.shot(SP+r"\work\mer_%s.png"%th); n.close(); time.sleep(.5)
        n=None
    if part=="tabs":
        n=Npp(V,port,[w("a.md","# A\n\n"+f(D["flowchart"])),w("b.md","# B\n\n"+f(D["pie"])+f(D["er"])),w("c.md","# C\n\nno diagram\n")]); n.cmd("Toggle Rendered View"); time.sleep(1.5)
        for i in range(24): S(n.h,NPPMSG+28,0,i%3); time.sleep(.02+.03*(i%4))
        ok=[]
        for i,(nm,k_) in enumerate((("a",1),("b",2),("c",0))): S(n.h,NPPMSG+28,0,i); time.sleep(.6); c=page("/%s.md"%nm,k_); ok.append((nm,c.ev("document.querySelector('h1').innerText"),c.ev("document.querySelectorAll('.nmf-mermaid svg').length")))
        P("after 24 quick tab switches",ok)
finally:
    if n: n.close()

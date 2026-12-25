import sys; from npp import *
kind,port=sys.argv[1],int(sys.argv[2]); iso(False,"n%d"%port); d=SP+r"\work\docs%d"%port; os.makedirs(d,exist_ok=True); R=os.environ["NMF_REPO"]
if kind=="plain": md="# Doc\n\n"+"\n\n".join(f"Paragraph {i} "+"some words here "*(4+(i*7)%23) for i in range(200))+"\n"
elif kind=="real": md=open(R+r"\README.md",encoding="utf-8").read()+"\n\n"+open(R+r"\CHANGELOG.md",encoding="utf-8").read()
elif kind=="spec": md=open(SP+r"\deps\cmark-gfm-src\test\spec.txt",encoding="utf-8").read()
else: md="---\ntitle: x\ntags: [a, b]\n---\n\n# Mixed\n\n"+"".join(f"## Part {i}\n\nText with a note[^n{i}] and\nmore lines\nin one paragraph\n\n```cpp\n"+"\n".join(f"int v{j} = {j};" for j in range(25))+"\n```\n\n| a | b |\n|---|---|\n"+"".join(f"| {j} | x |\n" for j in range(12))+"\n- one\n- two\n  - three\n\n    para\n\n> quote\n> more\n\n<div>\nraw html\n<p>x</p>\n</div>\n\n[^n%d]: Footnote %d text\n\n"%(i,i) for i in range(12))+"end\n"
open(d+r"\a.md","w",encoding="utf-8",newline="\r\n").write(md); N=md.count("\n")+1
n=Npp("new",port,[d+r"\a.md"]); s=n.cur()
try:
    S(s,2268,0,0); n.cmd("Toggle Rendered View"); c=CDP(port,match=lambda t:"0.0.0.1" in t["url"])
    while c.ev("document.readyState")!="complete" or not c.ev("!!window.nmfPreview"): time.sleep(.05)
    time.sleep(.5)
    js="""(()=>{const P=nmfPreview,maxY=document.documentElement.scrollHeight-innerHeight; let lost=[],off=[],n=0;
      for(let l=1;l<=%d;l++){ P.place(l,0); const y=scrollY; if(y<=0||y>=maxY-2) continue; n++; scrollTo(0,y>200?0:9999); scrollTo(0,y); 
        P.place(1e9,1); scrollTo(0,0); scrollTo({top:y+0,behavior:'instant'}); const a=P.capture().line; if(a<1) lost.push(l); else if(Math.floor(a+0.02)!==l) off.push([l,+a.toFixed(2)]); }
      let miss=0,tot=0,bad=[]; for(let y=5;y<maxY;y+=Math.max(7,maxY/1500)){ P.place(1e9,1); scrollTo({top:y,behavior:'instant'}); const y0=scrollY,a=P.capture().line; tot++; if(a<1){miss++;continue} P.place(a,P.capture().ratio); if(Math.abs(scrollY-y0)>2.5) bad.push([Math.round(y0),+a.toFixed(2),Math.round(scrollY)]); }
      const t0=performance.now(); for(let i=0;i<200;i++) P.capture(); return {n,lost:lost.length,off:off.length,offs:off.slice(0,8),miss,tot,bad:bad.length,bads:bad.slice(0,6),capture_ms:(performance.now()-t0)/200,height:maxY}})()"""%N
    r=c.ev(js); print(f"[{kind}] {N} lines, page {r['height']:.0f}px" if isinstance(r,dict) else r)
    if isinstance(r,dict): print(f"   line -> page -> line for {r['n']} lines: lost {r['lost']}, other line {r['off']} {r['offs']}"); print(f"   page -> line -> page for {r['tot']} positions: no line {r['miss']}, moved >2.5px {r['bad']} {r['bads']} | capture {r['capture_ms']:.3f} ms")
    n.cmd("Toggle Rendered View"); time.sleep(.5); FV=lambda: S(s,2221,S(s,2152)); import random; random.seed(3); bad=[]; T=0
    for L in random.sample(range(5,max(6,N-60)),14):
        S(s,2168,0,-99999); S(s,2168,0,L); time.sleep(.05); b=FV(); n.cmd("Toggle Rendered View"); time.sleep(.75 if T%2 else .05); n.cmd("Toggle Rendered View"); time.sleep(.15); T+=1
        if FV()!=b: bad.append((b,FV()))
    print(f"   real toggles there and back: {T}, line changed: {bad}")
finally: n.close()

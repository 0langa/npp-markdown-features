import sys; from npp import *
port=int(sys.argv[1]); variant=sys.argv[2] if len(sys.argv)>2 else "new"; iso(False,"n%d"%port); d=SP+r"\work\docs%d"%port; shutil.rmtree(d,ignore_errors=True); os.makedirs(d+r"\img ü",exist_ok=True); os.makedirs(d+r"\sub",exist_ok=True)
import zlib
def png(p,rgb):
    raw=b"".join(b"\0"+bytes(rgb)*40 for _ in range(30)); ch=lambda t,b: struct.pack(">I",len(b))+t+b+struct.pack(">I",zlib.crc32(t+b)&0xffffffff)
    open(p,"wb").write(b"\x89PNG\r\n\x1a\n"+ch(b"IHDR",struct.pack(">IIBBBBB",40,30,8,2,0,0,0))+ch(b"IDAT",zlib.compress(raw))+ch(b"IEND",b""))
png(d+r"\a.png",(255,0,0)); png(d+r"\img ü\b c.png",(0,255,0)); png(d+r"\100% #1.png",(0,0,255))
open(d+r"\note.md","w").write("# Note\n"); open(d+r"\secret.txt","w").write("secret")
absu="file:///"+(d+r"\a.png").replace("\\","/")
md=f"""# Doc one

<a href="#two">html link</a> [down](#two) [note](note.md) [dup](#two-1)

![rel](a.png) ![sub](img%20ü/b%20c.png) ![hash](100%25%20%231.png) <img id="abs" src="{absu}"> <img id="drv" src="{absu[8:]}"> ![missing](nope.png)

```cpp
int main() {{ return 0; }}
```

<script>document.title="PWNED"</script>
<img src=x onerror="document.title='PWNED2'">
<iframe src="secret.txt"></iframe>

## Two

"""+"\n\n".join("Paragraph %d some text"%i for i in range(120))+"\n\n## Two\n\nend\n"
open(d+r"\a.md","w",encoding="utf-8",newline="\r\n").write(md)
n=Npp(variant,port,[d+r"\a.md"])
try:
    t0=time.time(); n.cmd("Toggle Rendered View"); c=CDP(port,match=lambda t:"0.0.0.1" in t["url"]); 
    while c.ev('document.readyState')!="complete": time.sleep(.02)
    print("first preview after %.2fs"%(time.time()-t0)); print("url:",c.ev("location.href")); print("title:",c.ev("document.title"),"| compat:",c.ev("document.compatMode"))
    print("images:",c.ev("[...document.images].map(i=>[i.getAttribute('src').slice(-28),i.naturalWidth])")); print("highlighted:",c.ev("document.querySelectorAll('.hljs-keyword,.hljs-type,.hljs-number').length"))
    print("iframe:",c.ev("(()=>{const f=document.querySelector('iframe'); try { return f.contentDocument.body.innerText.slice(0,60) } catch(e) { return 'blocked '+e.name }})()"))
    print("anchor ids:",c.ev("[...document.querySelectorAll('h1,h2')].map(h=>h.id)"))
    f=n.focus(); print("focus after opening:",cls(f) if f else None)
    c.click('a[href="#two-1"]'); time.sleep(.6); print("anchor click: scrollY",c.ev("Math.round(scrollY)"),"heading top",c.ev("Math.round(document.getElementById('two-1').getBoundingClientRect().top)"),"url",c.ev("location.hash"))
    time.sleep(.7); s=n.cur(); n.cmd("Toggle Rendered View"); time.sleep(.4); L=S(s,2221,S(s,2152)); print("back to source at line",L+1,"| last heading is line",n.text(s).replace("\r\n","\n").split("\n").index("## Two",30)+1,"| focus:",cls(n.focus()))
    n.cmd("Toggle Rendered View"); time.sleep(.8); print("again: scrollY",c.ev("Math.round(scrollY)"))
    ts=[]
    for i in range(5):
        S(n.h,NPPMSG+101,0,0); n.settext(n.text(s).replace("end","end%d"%i),s); t0=time.time(); S(n.h,0x111,41006,0)
        while not (c.ev("document.body.innerText") or "").rstrip().endswith("end"+"".join(str(j) for j in range(i,-1,-1))) and time.time()-t0<8: time.sleep(.005)
        ts.append(round(time.time()-t0,3))
    now=c.ev("Math.round(scrollY)"); time.sleep(.4); print("re-render after save (s):",ts,"scrollY at once",now,"and 0.4 s later",c.ev("Math.round(scrollY)")); print("console/log errors:",c.ev("performance.getEntriesByType('resource').map(r=>[r.name.slice(0,60),Math.round(r.duration)])"))
    n.shot(SP+r"\work\v_view.png"); c.shot(SP+r"\work\v_view_page.png")
finally: n.close()

# Which frames does the user really see while the preview is refreshed after a save?
import sys; from npp import *
port=int(sys.argv[1]); mer=len(sys.argv)>2 and sys.argv[2]=="mermaid"; iso(False,"n%d"%port); d=SP+r"\work\docs%d"%port; os.makedirs(d,exist_ok=True)
body="# Doc\n\n"+("![](p.png)\n\n" if "image" in sys.argv else "")+("```mermaid\nflowchart TD\n A-->B\n B-->C\n```\n\n" if mer else "")+"".join(f"Line {i} of the text\n\n" for i in range(300))+"end\n"; open(d+r"\a.md","w",newline="\r\n").write(body)
import zlib
ch=lambda a,b: struct.pack(">I",len(b))+a+b+struct.pack(">I",zlib.crc32(a+b)&0xffffffff)
open(d+r"\p.png","wb").write(b"\x89PNG\r\n\x1a\n"+ch(b"IHDR",struct.pack(">IIBBBBB",400,300,8,2,0,0,0))+ch(b"IDAT",zlib.compress(b"".join(b"\0"+bytes((200,80,80))*400 for _ in range(300))))+ch(b"IEND",b""))
n=Npp(os.environ.get("NMF_VARIANT","new"),port,[d+r"\a.md"]); s=n.cur()
try:
    n.cmd("Toggle Rendered View"); time.sleep(1.6); c=CDP(port,match=lambda x:"0.0.0.1" in x["url"]); c.ev("scrollTo(0,4501)"); time.sleep(.5); y0=c.ev("scrollY")
    c.cmd("Page.enable"); c.cmd("Page.startScreencast",format="jpeg",quality=10,maxWidth=200,maxHeight=200,everyNthFrame=1); c.drain(.4); c.events.clear(); bad=[]; tot=0
    for i in range(12):
        n.settext(n.text(s).replace("end","end%d"%(i%10),1),s); S(n.h,0x111,41006,0); e=time.time()+.45*SLOW; fr=[]
        while time.time()<e:
            c.drain(.03)
            for ev in c.events:
                if ev.get("method")=="Page.screencastFrame":
                    m=ev["params"]["metadata"]; fr.append((round(m["scrollOffsetY"]),m["timestamp"])); c.n+=1; 
                    d_=json.dumps({"id":c.n,"method":"Page.screencastFrameAck","params":{"sessionId":ev["params"]["sessionId"]}}).encode(); mk=os.urandom(4); L=len(d_); c.k.sendall(b"\x81"+(bytes([128|L]) if L<126 else b"\xfe"+struct.pack(">H",L))+mk+bytes(x^mk[j&3] for j,x in enumerate(d_)))
            c.events.clear()
        tot+=len(fr)
        for j,(y,t_) in enumerate(fr):
            if abs(y-y0)>3: bad.append((y,round((fr[j+1][1]-t_)*1000) if j+1<len(fr) else None))
    print("frames",tot,"in 12 refreshes | frames elsewhere",len(bad),"| (position, ms shown)",bad[:12],"| end",c.ev("scrollY"),"of",y0)
finally: n.close()

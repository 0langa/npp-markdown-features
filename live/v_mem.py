# Memory of the Notepad++ process over many refreshes of a big document
import sys; from npp import *
port=int(sys.argv[1]); iso(False,"n%d"%port); d=SP+r"\work\docs%d"%port; os.makedirs(d,exist_ok=True); open(d+r"\a.md","w").write("# Big\n\n"+"".join(f"## H{i}\n\nSome *text* with `code` and a [link](x.md).\n\n| a | b |\n|---|---|\n| {i} | 2 |\n\n" for i in range(9000)))
class PMC(C.Structure): _fields_=[("cb",W.DWORD),("pf",W.DWORD)]+[(x,C.c_size_t) for x in("pws","ws","qpp","qp","qpnp","qnp","pfu","ppfu","priv")]
ps=C.WinDLL("psapi"); ps.GetProcessMemoryInfo.argtypes=[W.HANDLE,C.c_void_p,W.DWORD]
n=Npp("new",port,[d+r"\a.md"]); s=n.cur()
def mb(): m=PMC(); m.cb=C.sizeof(PMC); ps.GetProcessMemoryInfo(n.ph,C.byref(m),m.cb); return round(m.priv/1048576)
try:
    r=[mb()]; n.cmd("Toggle Rendered View"); time.sleep(3); r.append(mb())
    for i in range(170):
        S(s,2160,0,0); n.settext(n.text(s)[:900000]+"\nx%d\n"%i,s) if i==0 else S(s,2001,1,n.mem) if False else S(n.h,NPPMSG+99999,0,0)
        t=n.text(s) if i<1 else None; k.WriteProcessMemory(n.ph,n.mem,b"y\0",2,None); S(s,2003,0,n.mem); n.cmd(41006); time.sleep(.17)
        if i%17==16: r.append(mb())
    print("document KB",S(s,2006)//1024,"| private MB: start, preview, then every 17 refreshes",r)
finally: n.close()

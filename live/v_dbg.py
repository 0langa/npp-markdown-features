import sys; from npp import *
port=int(sys.argv[1]); iso(False,"n%d"%port); d=SP+r"\work\docs%d"%port; os.makedirs(d,exist_ok=True); open(d+r"\a.md","w").write("# A\n"); n=Npp("new",port,[d+r"\a.md"])
try:
    m=S(n.h,NPPMSG+25,1,0); found=[]
    def walk(menu):
        for i in range(u.GetMenuItemCount(menu)):
            g=C.create_unicode_buffer(200); u.GetMenuStringW(menu,i,g,199,0x400); sub=u.GetSubMenu(menu,i)
            if sub: walk(sub)
            elif "ebug" in g.value or "bout" in g.value: found.append((g.value,u.GetMenuItemID(menu,i)))
    walk(m); print("menu entries:",found); n.cmd([i for x,i in found if "ebug" in x][0],post=True); time.sleep(1)
    u.SendMessageW.argtypes=[W.HWND,W.UINT,C.c_size_t,C.c_void_p]
    for h in [e for t in tops(n.p.pid) if cls(t)=="#32770" for e in kids(t) if cls(e)=="Edit"]:
        g=C.create_unicode_buffer(4000); u.SendMessageW(h,0xD,4000,g); print("text:",[l for l in g.value.split("\r\n") if "bit" in l.lower() or "Features" in l][:4])
finally: n.close()

import sys,os,time,shutil; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import lab; from lab import *
NPPMSG=0x400+1000; NOVIS=False
u.SendMessageW.argtypes=[W.HWND,W.UINT,C.c_size_t,C.c_ssize_t]; u.SendMessageW.restype=C.c_ssize_t
u.PostMessageW.argtypes=[W.HWND,W.UINT,C.c_size_t,C.c_ssize_t]
u.GetWindowLongPtrW.argtypes=[W.HWND,C.c_int]; u.GetWindowLongPtrW.restype=C.c_ssize_t
u.GetSubMenu.argtypes=[W.HANDLE,C.c_int]; u.GetSubMenu.restype=W.HANDLE
u.GetMenuItemCount.argtypes=[W.HANDLE]; u.GetMenuItemID.argtypes=[W.HANDLE,C.c_int]; u.GetMenuItemID.restype=W.UINT
u.GetMenuStringW.argtypes=[W.HANDLE,W.UINT,W.LPWSTR,C.c_int,W.UINT]
ENUM=C.WINFUNCTYPE(W.BOOL,W.HWND,W.LPARAM)
S=lambda h,m,w=0,l=0: u.SendMessageW(h,m,w,l)
def cls(h): b=C.create_unicode_buffer(256); u.GetClassNameW(h,b,256); return b.value
def txt(h): b=C.create_unicode_buffer(512); u.GetWindowTextW(h,b,512); return b.value
def tops(pid=None):
    r=[]
    def f(h,l):
        p=W.DWORD(); u.GetWindowThreadProcessId(h,C.byref(p))
        if pid is None or p.value==pid: r.append(h)
        return True
    u.EnumDesktopWindows.argtypes=[W.HANDLE,ENUM,W.LPARAM]; u.EnumDesktopWindows(None,ENUM(f),0); return r
def kids(h):
    r=[]; u.EnumChildWindows(h,ENUM(lambda c,l:(r.append(c),True)[1]),0); return r
class GUI(C.Structure): _fields_=[("cb",W.DWORD),("flags",W.DWORD)]+[(n,W.HWND) for n in("active","focus","capture","menu","move","caret")]+[("rc",W.RECT)]
class Npp:
    def __init__(s,variant,port,files,cfg=None,fresh=True,extra=(),gui=''):
        s.dir=SP+r"\npp\%s"%(variant+os.environ.get("NMF_SUFFIX","")); s.port=port
        s.home=SP+r"\work\npp_%s_%d"%(variant,port)
        if fresh and os.path.isdir(s.home): shutil.rmtree(s.home,ignore_errors=True)
        os.makedirs(s.home,exist_ok=True)
        app=s.home+r"\app"
        if not os.path.isdir(app): shutil.copytree(s.dir,app,ignore=shutil.ignore_patterns("localization","themes","Config","config.xml","session.xml"))
        s.dir=app; s.set=app; os.makedirs(s.set+r"\plugins\Config\NppMarkdownFeatures",exist_ok=True)
        if cfg: json.dump(cfg,open(s.set+r"\plugins\Config\NppMarkdownFeatures\settings.json","w"))
        if fresh: open(s.set+r"\config.xml","w").write('<?xml version="1.0" encoding="UTF-8" ?><NotepadPlus><GUIConfigs><GUIConfig name="noUpdate">yes</GUIConfig><GUIConfig name="RememberLastSession">no</GUIConfig><GUIConfig name="StatusBar">show</GUIConfig><GUIConfig name="AppPosition" x="0" y="0" width="1500" height="900" isMaximized="no" />'+gui+'</GUIConfigs></NotepadPlus>')
        s.p=launch([s.dir+r"\notepad++.exe","-multiInst","-nosession"]+list(extra)+list(files),env={"LOCALAPPDATA":s.home+r"\local","WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS":f"--remote-debugging-port={port}"},cwd=s.home)
        end=time.time()+20; s.h=None
        while time.time()<end and not s.h:
            for h in tops(s.p.pid):
                if cls(h)=="Notepad++" and (NOVIS or u.IsWindowVisible(h)): s.h=h
            time.sleep(.1)
        if not s.h: raise RuntimeError("no npp window; "+str([(cls(h),txt(h)) for h in tops(s.p.pid)]))
        time.sleep(1.2); s.tid=u.GetWindowThreadProcessId(s.h,None)
        s.sci=[h for h in kids(s.h) if cls(h)=="Scintilla" and u.GetParent(h)==s.h][:2]
        s.cmds=s._cmds()
        k.OpenProcess.restype=W.HANDLE; s.ph=k.OpenProcess(0x38|0x400,False,s.p.pid)
        k.VirtualAllocEx.restype=C.c_void_p; k.VirtualAllocEx.argtypes=[W.HANDLE,C.c_void_p,C.c_size_t,W.DWORD,W.DWORD]
        s.mem=k.VirtualAllocEx(s.ph,None,1<<20,0x3000,4)
        k.ReadProcessMemory.argtypes=[W.HANDLE,C.c_void_p,C.c_void_p,C.c_size_t,C.c_void_p]; k.WriteProcessMemory.argtypes=k.ReadProcessMemory.argtypes
    def _cmds(s):
        m=S(s.h,NPPMSG+25,0,0); out={}
        def walk(menu):
            for i in range(u.GetMenuItemCount(menu)):
                b=C.create_unicode_buffer(200); u.GetMenuStringW(menu,i,b,199,0x400); sub=u.GetSubMenu(menu,i)
                if sub: walk(sub)
                elif b.value: out[b.value.split("\t")[0].replace("&","")]=u.GetMenuItemID(menu,i)
        walk(m); return out
    def cmd(s,name,post=False): (u.PostMessageW if post else S)(s.h,0x111,s.cmds[name] if isinstance(name,str) else name,0)
    def cur(s):
        k.WriteProcessMemory(s.ph,s.mem,C.byref(C.c_int(0)),4,None); S(s.h,NPPMSG+4,0,s.mem); v=C.c_int(); k.ReadProcessMemory(s.ph,s.mem,C.byref(v),4,None); return s.sci[v.value]
    def text(s,h=None):
        h=h or s.cur(); n=S(h,2006); S(h,2182,n+1,s.mem); b=C.create_string_buffer(n+1); k.ReadProcessMemory(s.ph,s.mem,b,n,None); return b.raw[:n].decode("utf-8","replace")
    def settext(s,t,h=None):
        h=h or s.cur(); d=t.encode()+b"\0"; k.WriteProcessMemory(s.ph,s.mem,d,len(d),None); S(h,2181,0,s.mem)
    def focus(s):
        g=GUI(); g.cb=C.sizeof(GUI); u.GetGUIThreadInfo(s.tid,C.byref(g)); return g.focus
    def style(s,h): return u.GetWindowLongPtrW(h,-16)
    def bars(s,h): st=s.style(h); return ("V" if st&0x200000 else "-")+("H" if st&0x100000 else "-")
    def status(s,part):
        b=[h for h in kids(s.h) if cls(h)=="msctls_statusbar32"][0]; n=S(b,0x40C,part)&0xffff; S(b,0x40D,part,s.mem); r=C.create_unicode_buffer(n+1); k.ReadProcessMemory(s.ph,s.mem,r,n*2,None); return r.value
    def shot(s,path,h=None):
        import PIL.Image as I
        h=h or s.h; g=C.WinDLL("gdi32"); r=W.RECT(); u.GetWindowRect(h,C.byref(r)); w,ht=r.right-r.left,r.bottom-r.top
        u.GetDC.restype=W.HANDLE; g.CreateCompatibleDC.restype=W.HANDLE; g.CreateCompatibleDC.argtypes=[W.HANDLE]; g.CreateCompatibleBitmap.restype=W.HANDLE; g.CreateCompatibleBitmap.argtypes=[W.HANDLE,C.c_int,C.c_int]; g.SelectObject.argtypes=[W.HANDLE,W.HANDLE]; g.GetDIBits.argtypes=[W.HANDLE,W.HANDLE,W.UINT,W.UINT,C.c_void_p,C.c_void_p,W.UINT]
        dc=u.GetDC(None); m=g.CreateCompatibleDC(dc); bm=g.CreateCompatibleBitmap(dc,w,ht); g.SelectObject(m,bm); u.PrintWindow.argtypes=[W.HWND,W.HANDLE,W.UINT]; u.PrintWindow(h,m,2)
        bi=(C.c_uint32*10)(40,w,C.c_uint32(-ht).value,1|(32<<16),0,0,0,0,0,0); buf=C.create_string_buffer(w*ht*4); g.GetDIBits(m,bm,0,ht,buf,bi,0)
        I.frombuffer("RGB",(w,ht),buf.raw,"raw","BGRX",0,1).save(path); return (w,ht)
    def close(s): kill(s.p)

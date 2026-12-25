# Isolated-desktop launcher + minimal DevTools client (stdlib only).
import ctypes as C, ctypes.wintypes as W, os, sys, time, json, socket, base64, struct, subprocess, threading, urllib.request
SP=os.environ["NMF_SP"]
u=C.WinDLL("user32",use_last_error=True); k=C.WinDLL("kernel32",use_last_error=True)
u.CreateWindowStationW.restype=W.HANDLE; u.CreateWindowStationW.argtypes=[W.LPCWSTR,W.DWORD,W.DWORD,C.c_void_p]
u.CreateDesktopW.restype=W.HANDLE; u.CreateDesktopW.argtypes=[W.LPCWSTR,W.LPCWSTR,C.c_void_p,W.DWORD,W.DWORD,C.c_void_p]
u.SetProcessWindowStation.argtypes=[W.HANDLE]; u.SetThreadDesktop.argtypes=[W.HANDLE]
u.GetUserObjectInformationW.argtypes=[W.HANDLE,C.c_int,C.c_void_p,W.DWORD,C.c_void_p]
DESK=None
SLOW=float(os.environ.get("NMF_SLOW","1")); _sleep=time.sleep; time.sleep=lambda s: _sleep(s*SLOW)
def iso(winsta=True,name="nmfdesk"):
    global DESK
    if winsta:
        h=u.CreateWindowStationW(None,0,0x37F,None)
        if not h: raise OSError("winsta %d"%C.get_last_error())
        if not u.SetProcessWindowStation(h): raise OSError("setwinsta %d"%C.get_last_error())
        b=C.create_unicode_buffer(256); u.GetUserObjectInformationW(h,2,b,512,None); ws=b.value
    else:
        u.GetProcessWindowStation.restype=W.HANDLE; b=C.create_unicode_buffer(256); u.GetUserObjectInformationW(u.GetProcessWindowStation(),2,b,512,None); ws=b.value
    d=u.CreateDesktopW(name,None,None,0,0x1FF,None)
    if not d: raise OSError("desk %d"%C.get_last_error())
    if not u.SetThreadDesktop(d): raise OSError("setdesk %d"%C.get_last_error())
    DESK=ws+"\\"+name; return DESK
def launch(cmd,env=None,cwd=None,out=None):
    si=subprocess.STARTUPINFO(); si.lpDesktop=None
    # subprocess cannot set lpDesktop, so call CreateProcessW directly
    class SI(C.Structure): _fields_=[("cb",W.DWORD),("r",W.LPWSTR),("desk",W.LPWSTR),("title",W.LPWSTR)]+[(n,W.DWORD) for n in ("x","y","xs","ys","xc","yc","fill","flags")]+[("show",W.WORD),("cr2",W.WORD),("lr2",C.c_void_p),("hin",W.HANDLE),("hout",W.HANDLE),("herr",W.HANDLE)]
    class PI(C.Structure): _fields_=[("hp",W.HANDLE),("ht",W.HANDLE),("pid",W.DWORD),("tid",W.DWORD)]
    s=SI(); s.cb=C.sizeof(SI); s.desk=DESK; p=PI()
    f=None
    if out:
        import msvcrt
        f=open(out,"wb"); h=msvcrt.get_osfhandle(f.fileno()); os.set_handle_inheritable(h,True)
        s.flags=0x100; s.hout=h; s.herr=h
    e=dict(os.environ); e.update(env or {})
    eb="".join(f"{a}={b}\0" for a,b in sorted(e.items(),key=lambda t:t[0].upper()))+"\0"
    ebuf=C.create_unicode_buffer(eb,len(eb)+1)
    line=C.create_unicode_buffer(subprocess.list2cmdline(cmd))
    k.CreateProcessW.argtypes=[W.LPCWSTR,W.LPWSTR,C.c_void_p,C.c_void_p,W.BOOL,W.DWORD,C.c_void_p,W.LPCWSTR,C.c_void_p,C.c_void_p]
    if not k.CreateProcessW(None,line,None,None,bool(out),0x400|0x08000000,ebuf,cwd,C.byref(s),C.byref(p)): raise OSError("CreateProcess %d"%C.get_last_error())
    if f: f.close()
    return p
def kill(p):
    subprocess.run(["taskkill","/T","/F","/PID",str(p.pid)],capture_output=True)
class CDP:
    def __init__(s,port,timeout=20,match=None):
        end=time.time()+timeout; t=None
        while time.time()<end:
            try:
                L=json.load(urllib.request.urlopen(f"http://127.0.0.1:{port}/json",timeout=2))
                L=[x for x in L if x["type"]=="page" and (match is None or match(x))]
                if L: t=L[0]; break
            except Exception: pass
            time.sleep(.1)
        if not t: raise RuntimeError("no devtools target")
        s.target=t; s.port=port; path=t["webSocketDebuggerUrl"].split(str(port),1)[1]
        s.k=socket.create_connection(("127.0.0.1",port)); key=base64.b64encode(os.urandom(16)).decode()
        s.k.sendall(f"GET {path} HTTP/1.1\r\nHost: 127.0.0.1:{port}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: {key}\r\nSec-WebSocket-Version: 13\r\n\r\n".encode())
        s.b=b""
        while b"\r\n\r\n" not in s.b: s.b+=s.k.recv(65536)
        s.b=s.b.split(b"\r\n\r\n",1)[1]; s.n=0; s.events=[]
        # DevTools already lists the new address while the empty start page is still shown
        end=time.time()+10
        while match and "0.0.0.1" in t["url"] and time.time()<end:
            try:
                if s.ev("location.href!='about:blank' && !!window.nmfPreview") is True: break
            except RuntimeError: pass
            _sleep(.02)
    def _need(s,n):
        while len(s.b)<n:
            d=s.k.recv(1<<20)
            if not d: raise ConnectionError
            s.b+=d
        r,s.b=s.b[:n],s.b[n:]; return r
    def _frame(s):
        out=b""
        while True:
            h=s._need(2); op=h[0]&15; ln=h[1]&127
            if ln==126: ln=struct.unpack(">H",s._need(2))[0]
            elif ln==127: ln=struct.unpack(">Q",s._need(8))[0]
            d=s._need(ln)
            if op in(8,): raise ConnectionError("closed")
            if op in(9,10): continue
            out+=d
            if h[0]&128: return out
    def cmd(s,m,timeout=20,**p):
        s.n+=1; i=s.n; d=json.dumps({"id":i,"method":m,"params":p}).encode(); mask=os.urandom(4)
        L=len(d); hd=b"\x81"+(bytes([128|L]) if L<126 else b"\xfe"+struct.pack(">H",L) if L<65536 else b"\xff"+struct.pack(">Q",L))
        s.k.sendall(hd+mask+bytes(c^mask[j&3] for j,c in enumerate(d))); s.k.settimeout(timeout)
        while True:
            r=json.loads(s._frame())
            if r.get("id")==i:
                if "error" in r: raise RuntimeError(r["error"])
                return r["result"]
            s.events.append(r)
    def drain(s,secs):
        end=time.time()+secs
        while time.time()<end:
            s.k.settimeout(max(.05,end-time.time()))
            try: s.events.append(json.loads(s._frame()))
            except (socket.timeout,TimeoutError): break
    def ev(s,js,**kw):
        r=s.cmd("Runtime.evaluate",expression=js,returnByValue=True,awaitPromise=True,**kw)
        if "exceptionDetails" in r: return "EXC "+str(r["exceptionDetails"].get("exception",{}).get("description",r["exceptionDetails"]))[:300]
        return r["result"].get("value")
    def click(s,sel,button="left",modifiers=0):
        p=s.ev(f"(()=>{{const e=document.querySelector({json.dumps(sel)}); if(!e) return null; e.scrollIntoView({{block:'center'}}); const r=e.getBoundingClientRect(); return [r.left+r.width/2,r.top+r.height/2]}})()")
        if not p: return False
        for t in("mouseMoved","mousePressed","mouseReleased"): s.cmd("Input.dispatchMouseEvent",type=t,x=p[0],y=p[1],button="none" if t=="mouseMoved" else button,clickCount=0 if t=="mouseMoved" else 1,modifiers=modifiers)
        return p
    def shot(s,path,**kw):
        r=s.cmd("Page.captureScreenshot",format="png",**kw); open(path,"wb").write(base64.b64decode(r["data"])); return path
def targets(port): return [(t["type"],t["url"][:160]) for t in json.load(urllib.request.urlopen(f"http://127.0.0.1:{port}/json",timeout=3))]

# Runs a command without administrator rights, like a normal user would run it.
# GitHub's job is elevated, and WebView2 then ignores the debugging port.
import ctypes as C, ctypes.wintypes as W, os, subprocess, sys
a=C.WinDLL("advapi32",use_last_error=True); k=C.WinDLL("kernel32",use_last_error=True); V=C.c_void_p
def ok(r,what):
    if not r: raise OSError("%s failed: %d"%(what,C.get_last_error()))
k.GetCurrentProcess.restype=W.HANDLE; k.GetStdHandle.restype=W.HANDLE; k.SetHandleInformation.argtypes=[W.HANDLE,W.DWORD,W.DWORD]
a.OpenProcessToken.argtypes=[W.HANDLE,W.DWORD,V]; a.CreateRestrictedToken.argtypes=[W.HANDLE,W.DWORD,W.DWORD,V,W.DWORD,V,W.DWORD,V,V]
a.GetTokenInformation.argtypes=[W.HANDLE,C.c_int,V,W.DWORD,V]; a.SetTokenInformation.argtypes=[W.HANDLE,C.c_int,V,W.DWORD]; a.GetLengthSid.argtypes=[V]
a.ConvertSidToStringSidW.argtypes=[V,V]; a.ConvertStringSidToSidW.argtypes=[W.LPCWSTR,V]; a.ConvertStringSecurityDescriptorToSecurityDescriptorW.argtypes=[W.LPCWSTR,W.DWORD,V,V]; a.GetSecurityDescriptorDacl.argtypes=[V,V,V,V]
t=W.HANDLE(); ok(a.OpenProcessToken(k.GetCurrentProcess(),0xF01FF,C.byref(t)),"OpenProcessToken")
r=W.HANDLE(); ok(a.CreateRestrictedToken(t,4,0,None,0,None,0,None,C.byref(r)),"CreateRestrictedToken")  # LUA_TOKEN
b=C.create_string_buffer(512); n=W.DWORD(); ok(a.GetTokenInformation(t,1,b,512,C.byref(n)),"TokenUser"); user=C.cast(b,C.POINTER(V))[0]; s=W.LPWSTR(); ok(a.ConvertSidToStringSidW(user,C.byref(s)),"sid")
class SidAttr(C.Structure): _fields_=[("sid",V),("attr",W.DWORD)]
owner=V(user); ok(a.SetTokenInformation(r,4,C.byref(owner),C.sizeof(owner)),"owner")
sd=V(); ok(a.ConvertStringSecurityDescriptorToSecurityDescriptorW("D:(A;;GA;;;%s)(A;;GA;;;SY)(A;;GA;;;BA)"%s.value,1,C.byref(sd),None),"sddl"); p,d,f=W.BOOL(),V(),W.BOOL(); ok(a.GetSecurityDescriptorDacl(sd,C.byref(p),C.byref(d),C.byref(f)),"dacl"); ok(a.SetTokenInformation(r,6,C.byref(d),C.sizeof(d)+64),"default dacl")
m=V(); ok(a.ConvertStringSidToSidW("S-1-16-8192",C.byref(m)),"medium"); l=SidAttr(m.value,0x20); ok(a.SetTokenInformation(r,25,C.byref(l),C.sizeof(l)+a.GetLengthSid(m)),"integrity")
class SI(C.Structure): _fields_=[("cb",W.DWORD),("r",W.LPWSTR),("desk",W.LPWSTR),("title",W.LPWSTR)]+[(x,W.DWORD) for x in("x","y","xs","ys","xc","yc","fill","flags")]+[("show",W.WORD),("cr2",W.WORD),("lr2",V),("hin",W.HANDLE),("hout",W.HANDLE),("herr",W.HANDLE)]
class PI(C.Structure): _fields_=[("hp",W.HANDLE),("ht",W.HANDLE),("pid",W.DWORD),("tid",W.DWORD)]
i=SI(); i.cb=C.sizeof(SI); i.flags=0x100; i.hin,i.hout,i.herr=[k.GetStdHandle(W.DWORD(x&0xffffffff)) for x in(-10,-11,-12)]
for h in(i.hin,i.hout,i.herr): k.SetHandleInformation(h,1,1)
sys.stdout.flush(); q=PI(); a.CreateProcessAsUserW.argtypes=[W.HANDLE,W.LPCWSTR,W.LPWSTR,V,V,W.BOOL,W.DWORD,V,W.LPCWSTR,V,V]
ok(a.CreateProcessAsUserW(r,None,C.create_unicode_buffer(subprocess.list2cmdline(sys.argv[1:])),None,None,True,0,None,os.getcwd(),C.byref(i),C.byref(q)),"CreateProcessAsUser")
k.WaitForSingleObject(q.hp,0xffffffff); c=W.DWORD(); k.GetExitCodeProcess(q.hp,C.byref(c)); sys.exit(c.value)

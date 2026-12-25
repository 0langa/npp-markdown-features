# What kind of machine is this, and can it show windows?
import ctypes as C, ctypes.wintypes as W, glob, os, platform, struct, sys, sysconfig, winreg
u=C.WinDLL("user32",use_last_error=True); k=C.WinDLL("kernel32"); P=lambda a,*b: print(a.ljust(26),*b,flush=True)
def reg(path,name,root=winreg.HKEY_LOCAL_MACHINE):
    try:
        with winreg.OpenKey(root,path) as h: return winreg.QueryValueEx(h,name)[0]
    except OSError as e: return "none"
P("processor",reg(r"HARDWARE\DESCRIPTION\System\CentralProcessor\0","ProcessorNameString"),"|",os.cpu_count(),"cores |",os.environ.get("PROCESSOR_IDENTIFIER"))
P("computer",reg(r"HARDWARE\DESCRIPTION\System\BIOS","SystemManufacturer"),reg(r"HARDWARE\DESCRIPTION\System\BIOS","SystemProductName"))
P("windows",platform.platform(),reg(r"SOFTWARE\Microsoft\Windows NT\CurrentVersion","ProductName"),reg(r"SOFTWARE\Microsoft\Windows NT\CurrentVersion","DisplayVersion"))
P("python",sys.version.split()[0],sysconfig.get_platform()); s=W.DWORD(); k.ProcessIdToSessionId(k.GetCurrentProcessId(),C.byref(s))
def name(h): b=C.create_unicode_buffer(256); u.GetUserObjectInformationW(W.HANDLE(h),2,b,512,None); return b.value
u.GetProcessWindowStation.restype=C.c_void_p; u.GetThreadDesktop.restype=C.c_void_p; P("session",s.value,"| console session",k.WTSGetActiveConsoleSessionId(),"| station",name(u.GetProcessWindowStation()),"| desktop",name(u.GetThreadDesktop(k.GetCurrentThreadId())))
P("elevated",C.WinDLL("shell32").IsUserAnAdmin(),"| smart app control",reg(r"SYSTEM\CurrentControlSet\Control\CI\Policy","VerifiedAndReputablePolicyState"),"| dark apps",reg(r"Software\Microsoft\Windows\CurrentVersion\Themes\Personalize","AppsUseLightTheme",winreg.HKEY_CURRENT_USER))
class DM(C.Structure): _fields_=[("name",C.c_wchar*32),("a",W.WORD),("b",W.WORD),("size",W.WORD),("extra",W.WORD),("fields",W.DWORD),("pos",C.c_long*2),("ori",W.DWORD),("fix",W.DWORD),("c",C.c_short*5),("form",C.c_wchar*32),("log",W.WORD),("bpp",W.DWORD),("w",W.DWORD),("h",W.DWORD),("rest",W.DWORD*10)]
size=lambda: (u.GetSystemMetrics(0),u.GetSystemMetrics(1)); modes=set(); i=0; d=DM(); d.size=C.sizeof(DM)
while u.EnumDisplaySettingsW(None,i,C.byref(d)): modes.add((d.w,d.h)); i+=1
P("screen",size(),"dpi",u.GetDpiForSystem(),"| modes",sorted(modes)[-6:])
for want in((1920,1080),(1920,1200),(1600,1200),(1680,1050)):
    if want in modes and size()[0]<1500:
        u.EnumDisplaySettingsW(None,-1,C.byref(d)); d.w,d.h=want; d.fields=0x180000; P("changed to",want,"result",u.ChangeDisplaySettingsW(C.byref(d),0),"now",size())
for f in glob.glob(r"C:\Program Files*\Microsoft\EdgeWebView\Application\*\EBWebView\*"): P("webview2",f)
P("webview2 registry",reg(r"SOFTWARE\WOW6432Node\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}","pv"))

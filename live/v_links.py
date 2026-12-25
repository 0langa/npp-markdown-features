import sys; from npp import *
part,port=sys.argv[1],int(sys.argv[2]); iso(False,"n%d"%port); d=SP+r"\work\docs%d"%port; shutil.rmtree(d,ignore_errors=True); os.makedirs(d+r"\sub dir",exist_ok=True)
log=d+r"\opened.log"; os.environ["NMF_OPEN_LOG"]=log
w=lambda n,s: open(d+"\\"+n,"w",encoding="utf-8",newline="\r\n").write(s)
w("other.md","# Other\n\n"+"text\n\n"*80+"## Größe & Ziel\n\nhere\n\n"+"text\n\n"*80); w("run.bat","@echo off\r\necho ran> \"%~dp0RAN.txt\"\n"); w("page.html","<script>1</script>"); w("doc.pdf","%PDF"); w("app.exe","MZ"); w("sub dir\\x.md","# X\n"); w("data.json","{}")
furl="file:///"+d.replace("\\","/")
links={"web":"https://example.com/a?b=1&c=2","rel":"other.md","frag":"other.md#größe--ziel","space":"sub%20dir/x.md","dir":"sub%20dir","bat":"run.bat","furlbat":furl+"/run.bat","exe":"app.exe","html":"page.html","pdf":"doc.pdf","json":"data.json","missing":"nope.md","mail":"mailto:a@b.example","settings":"ms-settings:about","unc":"\\\\\\\\198.51.100.7\\\\share\\\\x.txt","js":"javascript:document.title='PWNED'","self":"a.md#end","query":"other.md?raw=true"}
md="# Links\n\n"+"\n\n".join(f"[{k}]({v})" for k,v in links.items())+'\n\n<a id="blank" target="_blank" href="https://example.com/blank">blank</a> <a id="blankrel" target="_blank" href="other.md">blankrel</a>\n\n<form action="https://example.com/form"><button id="go">go</button></form>\n\n<meta http-equiv="refresh" content="1;url=https://example.com/refresh">\n\n## End\n\n'+"tail\n\n"*60
w("a.md",md); n=Npp("newlog",port,[d+r"\a.md"]); L=lambda: [x for x in (open(log,encoding="utf-8").read().split("\n") if os.path.exists(log) else []) if x]
P=lambda k,*a: print(k.ljust(10),*a)
title=lambda: os.path.basename(txt(n.h).split(" - ")[0]).lstrip("*")
dlgs=lambda: [h for h in tops(n.p.pid) if cls(h)=="#32770" and u.IsWindowVisible(h)]
def page(name):
    for i in range(100):
        try:
            c=CDP(port,timeout=5,match=lambda t: "0.0.0.1" in t["url"] and name in t["url"])
            if c.ev("document.readyState")=="complete": return c
        except Exception: pass
        time.sleep(.05)
def home():
    if title()!="a.md": S(n.h,NPPMSG+28,0,0); time.sleep(.5)
    return page("/a.md")
def click(sel,wait=.7,**kw):
    c=home(); b=len(L()); ok=c.click(sel,**kw); time.sleep(wait); return c,L()[b:],ok
def link(k): return f"document.querySelectorAll('p>a')"
try:
    n.cmd("Toggle Rendered View"); c=page("/a.md"); time.sleep(1.6); P("refresh","opened:",L(),"| url still a.md:",c.ev("location.pathname.endsWith('/a.md')"))
    K=list(links); href=lambda k: "p:nth-of-type(%d)>a"%(K.index(k)+1); assert c.ev("[...document.querySelectorAll('p>a')].slice(0,%d).map(a=>a.textContent)"%len(K))==K
    if part=="c":
        for k in("furlbat",): x=click(href(k),1.0); P(k,"opened:",x[1],"| tab:",title(),"| ran:",os.path.exists(d+r"\RAN.txt"))
        for ans in(7,6):
            c=home(); b=len(L()); c.click(href("unc")); time.sleep(.8); D=dlgs(); P("unc","dialog:",[[txt(z) for z in kids(h) if cls(z)=="Static" and txt(z)] for h in D],"| opened before answer:",L()[b:])
            if ans==7:
                for h in D: u.PostMessageW(h,0x111,ans,0)
                time.sleep(.5); P("unc","after No:",L()[b:],"| status:",n.status(0),"| tab:",title())
        for h in dlgs(): u.PostMessageW(h,0x111,7,0)
        time.sleep(.3)
        for f in("run.bat","doc.pdf"):
            c=home(); b=len(L()); c.cmd("Page.navigate",url=furl+"/"+f); time.sleep(1.0); P("drop "+f,"opened:",L()[b:],"| tab:",title(),"| ran:",os.path.exists(d+r"\RAN.txt"),"| page still:",home().ev("document.querySelector('h1').innerText"))
        c=home(); c.cmd("Page.navigate",url="https://example.com/scripted"); time.sleep(.8); P("scripted","opened:",L(),"| page:",c.ev("location.pathname.split('/').pop()"))
        sys.exit()
    if part=="a":
        for k in("web","mail","pdf","dir"): x=click(href(k)); P(k,"opened:",x[1],"| tab:",title())
        for k in("bat","furlbat","exe","html","json","space","rel","query"):
            x=click(href(k),1.0); P(k,"opened:",x[1],"| tab:",title(),"| ran:",os.path.exists(d+r"\RAN.txt"))
        x=click(href("frag"),1.2); q=page("other.md"); P("frag","tab:",title(),"| heading top in preview:",q and q.ev("Math.round([...document.querySelectorAll('h2')][0].getBoundingClientRect().top)"))
        n.cmd("Toggle Rendered View"); time.sleep(.4); s=n.cur(); P("frag","source first line:",repr(n.text().split("\r\n")[S(s,2221,S(s,2152))]))
    else:
        for sel in("#blank",): x=click(sel); P("_blank","opened:",x[1])
        x=click("#blankrel",1.0); P("_blank md","opened:",x[1],"| tab:",title())
        x=click(href("web"),modifiers=2); P("ctrl+click","opened:",x[1]); x=click(href("web"),button="middle"); P("middle","opened:",x[1])
        x=click("#go"); P("form","opened:",x[1])
        x=click(href("js")); P("js","title:",x[0].ev("document.title"),"opened:",x[1])
        x=click(href("missing")); P("missing","status:",n.status(0))
        for k in("settings","unc"):
            c=home(); b=len(L()); c.click(href(k)); time.sleep(.8); D=dlgs(); P(k,"dialog:",[[txt(z) for z in kids(h) if cls(z)=="Static" and txt(z)] for h in D],"| opened before answer:",L()[b:])
            for h in D: u.PostMessageW(h,0x111,7,0)
            time.sleep(.5); P(k,"after No -> opened:",L()[b:],"| dialogs left:",len(dlgs()))
        c=home(); c.ev("history.back()"); time.sleep(.6); P("back","url:",c.ev("location.pathname.split('/').pop()"),"| text ok:",c.ev("document.querySelector('h1').innerText"))
        x=click(href("self"),1.0); P("self#end","tab:",title(),"| End heading top:",home().ev("Math.round(document.getElementById('end').getBoundingClientRect().top)"),"| tabs:",S(n.h,NPPMSG+7,0,0))
finally: n.close()

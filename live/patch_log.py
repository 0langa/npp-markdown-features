# Replaces program launches by a log file in a copy of the source
import sys
b=sys.argv[1]+r"\src"
p=b+r"\plugin\LinkController.cpp"
t=open(p,encoding="utf-8").read(); a='::ShellExecute(nullptr, L"open", what.c_str(), nullptr, nullptr, SW_SHOWNORMAL);'
assert t.count(a)==1
t=t.replace(a,'{ wchar_t log[600]{}; ::GetEnvironmentVariableW(L"NMF_OPEN_LOG", log, 600); HANDLE f = ::CreateFileW(log, FILE_APPEND_DATA, 7, nullptr, OPEN_ALWAYS, 0, nullptr); const auto line = WideToUtf8(what) + "\\n"; DWORD n = 0; ::WriteFile(f, line.data(), static_cast<DWORD>(line.size()), &n, nullptr); ::CloseHandle(f); }')
open(p,"w",encoding="utf-8",newline="\n").write(t)
LOG='static void NmfLog(const char* what, unsigned a, unsigned b, unsigned c, unsigned d, HWND h) { wchar_t log[600]{}; if (!::GetEnvironmentVariableW(L"NMF_KEY_LOG", log, 600)) return; HANDLE f = ::CreateFileW(log, FILE_APPEND_DATA, 7, nullptr, OPEN_ALWAYS, 0, nullptr); char cls[64]{}; if (h) ::GetClassNameA(h, cls, 64); char line[300]; const int size = sprintf_s(line, "%s a=%u b=%u c=%u d=%u focus=%s\\n", what, a, b, c, d, cls); DWORD n = 0; ::WriteFile(f, line, static_cast<DWORD>(size), &n, nullptr); ::CloseHandle(f); }\n'
p=b+r"\rendering\WebViewHost.cpp"; t=open(p,encoding="utf-8").read()
a="    const auto down = [](int modifier) { return (::GetKeyState(modifier) & 0x8000) != 0; };\n"; assert t.count(a)==1
t=t.replace(a,a+'    NmfLog("accel key/ctrl/shift/alt", key, down(VK_CONTROL), down(VK_SHIFT), down(VK_MENU), ::GetFocus());\n').replace("namespace nmf {\nnamespace {\n","#include <cstdio>\nnamespace nmf {\nnamespace {\n"+LOG,1)
open(p,"w",encoding="utf-8",newline="\n").write(t)
t=open(p,encoding="utf-8").read(); a="    // Notepad++'s message loop matches posted keys"; assert t.count(a)==1
t=t.replace(a,'    NmfLog("posting key/down/lparam", key, status.WasKeyDown, static_cast<unsigned>(lParam), 0, ::GetFocus());\n    if (::GetEnvironmentVariableW(L"NMF_NO_POST", nullptr, 0)) return;\n'+a)
a2="    const bool systemKey = "; assert t.count(a2)==1; t=t.replace(a2,'    NmfLog("event kind/key", kind, key, static_cast<unsigned>(lParam) >> 24, 0, ::GetFocus());\n'+a2)
a="    switch (message) {\n        case WM_SIZE:"; assert t.count(a)==1
t=t.replace(a,'    if (message == WM_KEYDOWN || message == WM_SYSKEYDOWN || message == WM_SYSKEYUP || message == WM_SYSCHAR || message == WM_SYSCOMMAND) NmfLog("host got key/ctrl", static_cast<unsigned>(wParam), ::GetKeyState(VK_CONTROL) < 0, message, static_cast<unsigned>(lParam) >> 24, ::GetFocus());\n'+a); open(p,"w",encoding="utf-8",newline="\n").write(t)
p=b+r"\plugin\Plugin.cpp"; t=open(p,encoding="utf-8").read()
a="    const HWND focus = ::GetFocus();\n"; assert t.count(a)==1
t=t.replace(a,a+'    if (command > 40000) NmfLog("command/shortcut/visible/owns", command, shortcut, g_webView.IsVisibleFor(scintilla), g_webView.OwnsWindow(focus), focus);\n').replace("bool IsEditingCommand(",LOG+"\nbool IsEditingCommand(",1)
open(p,"w",encoding="utf-8",newline="\n").write(t)

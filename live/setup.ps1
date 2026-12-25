# Puts Notepad++ for ARM64 and both plugin builds in place
$ErrorActionPreference = 'Stop'
$sp = $env:NMF_SP
New-Item -ItemType Directory -Force "$sp\npp\new\plugins\NppMarkdownFeatures", "$sp\work", "$sp\logs", "$sp\deps\cmark-gfm-src\test" | Out-Null
Copy-Item build\arm64\_deps\cmark-gfm-src\test\*.txt "$sp\deps\cmark-gfm-src\test"
curl.exe -sSL --retry 5 --retry-all-errors -o "$sp\npp.zip" https://github.com/notepad-plus-plus/notepad-plus-plus/releases/download/v8.9.9.1/npp.8.9.9.1.portable.arm64.zip
if ((Get-FileHash "$sp\npp.zip").Hash -ne 'de0c5d1f15ccbdeac05421e1c282cb3d7e2da97bac674efa576d8ace04a5f20b') { throw 'Unexpected Notepad++ download' }
Expand-Archive "$sp\npp.zip" "$sp\npp\new" -Force
New-Item -ItemType Directory -Force "$sp\npp\new\plugins\NppMarkdownFeatures" | Out-Null
Copy-Item -Recurse "$sp\npp\new" "$sp\npp\newlog"
Expand-Archive (Get-Item dist\NppMarkdownFeatures-v*-win-arm64.zip) "$sp\zip" -Force
Copy-Item "$sp\zip\NppMarkdownFeatures.dll" "$sp\npp\new\plugins\NppMarkdownFeatures"
Copy-Item "$sp\log\build\arm64\bin\Release\NppMarkdownFeatures.dll" "$sp\npp\newlog\plugins\NppMarkdownFeatures"
foreach ($file in "$sp\npp\new\notepad++.exe", "$sp\npp\new\plugins\NppMarkdownFeatures\NppMarkdownFeatures.dll", "$sp\npp\newlog\plugins\NppMarkdownFeatures\NppMarkdownFeatures.dll") {
    $bytes = [IO.File]::ReadAllBytes($file)
    '{0:X4} {1} {2} {3}' -f [BitConverter]::ToUInt16($bytes, [BitConverter]::ToInt32($bytes, 0x3C) + 4), $bytes.Length, (Get-Item $file).VersionInfo.FileVersion, $file
}
if (-not (Get-ChildItem 'C:\Program Files (x86)\Microsoft\EdgeWebView\Application\*\msedgewebview2.exe' -ErrorAction SilentlyContinue)) {
    'Installing the WebView2 runtime'
    curl.exe -sSL --retry 5 -o "$sp\wv2.exe" 'https://go.microsoft.com/fwlink/p/?LinkId=2124703'
    if ((Get-AuthenticodeSignature "$sp\wv2.exe").Status -ne 'Valid') { throw 'Unsigned WebView2 installer' }
    Start-Process "$sp\wv2.exe" -ArgumentList '/silent', '/install' -Wait
    (Get-ChildItem 'C:\Program Files (x86)\Microsoft\EdgeWebView\Application\*\msedgewebview2.exe').FullName
}

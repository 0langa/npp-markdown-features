@echo off
rem Hashes of everything the core produces, to compare with x64
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do set VS=%%i
call "%VS%\VC\Auxiliary\Build\vcvarsall.bat" arm64 >nul
set B=build\arm64\_deps
set C=%B%\cmark-gfm-src
mkdir "%NMF_SP%\cmp" 2>nul
cl /nologo /std:c++17 /EHsc /MT /utf-8 /MP4 /O2 /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /DCMARK_GFM_STATIC_DEFINE /DCMARK_GFM_EXTENSIONS_STATIC_DEFINE /Isrc /I%C%\src /I%B%\cmark-gfm-build\src /I%C%\extensions /I%B%\cmark-gfm-build\extensions /I%B%\nlohmann_json-src\include live\compare.cpp src\core\*.cpp src\rendering\MarkdownRenderer.cpp /Fo"%NMF_SP%\cmp\\" /Fe"%NMF_SP%\cmp\compare.exe" /link %B%\cmark-gfm-build\src\cmark-gfm_static.lib %B%\cmark-gfm-build\extensions\cmark-gfm-extensions_static.lib user32.lib shell32.lib ole32.lib >"%NMF_SP%\logs\compare_build.txt" || (type "%NMF_SP%\logs\compare_build.txt" & exit /b 1)
"%NMF_SP%\cmp\compare.exe" 20000 %C%\test\spec.txt %C%\test\regression.txt %C%\test\extensions.txt %C%\test\smart_punct.txt >"%NMF_SP%\logs\compare_arm64.txt"
type "%NMF_SP%\logs\compare_arm64.txt"
fc /w live\compare_x64.txt "%NMF_SP%\logs\compare_arm64.txt"

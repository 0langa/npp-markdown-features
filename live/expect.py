import re,os,sys
d=os.environ["NMF_SP"]+r"\logs"+"\\"+sys.argv[1]
E={
"v_dbg":[r"\(ARM 64-bit\)",r"NppMarkdownFeatures \(1\.1\.1\)"],"v_mem":[r"private MB"],"v_first_real":[r"(?s)(in front: True \| colours before [123] \| preview after [\d.]+ s \| source again after [\d.]+ s \| second preview after [\d.]+ s.*?){4}"],
"v_links_a":[r"refresh +opened: \[\] \| url still a.md: True",r"web +opened: \['https://example.com/a\?b=1&c=2'\]",r"mail +opened: \['mailto:a@b.example'\]",r"pdf +opened: \['[A-Z]:.*doc.pdf'\] \| tab: a.md",r"dir +opened: \['[A-Z]:.*sub dir'\]",r"bat +opened: \[\] \| tab: run.bat \| ran: False",r"furlbat +opened: \[\] \| tab: run.bat \| ran: False",r"exe +opened: \[\] \| tab: app.exe \| ran: False",r"html +opened: \[\] \| tab: page.html",r"space +opened: \[\] \| tab: x.md",r"rel +opened: \[\] \| tab: other.md",r"frag +tab: other.md \| heading top in preview: 8",r"frag +source first line: '## Gr"],
"v_links_b":[r"_blank +opened: \['https://example.com/blank'\]",r"_blank md +opened: \[\] \| tab: other.md",r"ctrl\+click opened: \['https://example.com/a",r"middle +opened: \['https://example.com/a",r"form +opened: \[\]",r"js +title: +opened: \[\]",r"missing +status: Markdown Features: not found",r"settings +dialog: \[\['This link opens another app",r"settings +after No -> opened: \[\] \| dialogs left: 0",r"unc +dialog: \[\['This link opens a file on another computer",r"unc +after No -> opened: \[\] \| dialogs left: 0",r"back +url: a.md",r"self#end +tab: a.md \| End heading top: 0"],
"v_links_c":[r"unc +after No: \[\]",r"drop run.bat opened: \[\] \| tab: run.bat \| ran: False",r"drop doc.pdf opened: \['[A-Z]:.*doc.pdf'\] \| tab: a.md",r"scripted +opened: \['[A-Z]:.*doc.pdf'\] \| page: a.md"],
"v_flash_mermaid":[r"end 4502 of 4501"],"v_flash_image":[r"end 4502 of 4501"],
"v_view":[r"\['a.png', 40\], \['img%20%C3%BC/b%20c.png', 40\], \['100%25%20%231.png', 40\]",r"highlighted: 3",r"anchor click: scrollY 4501",r"back to source at line 225",r"0.4 s later 4501"],
"v_sync_plain":[r"lost 0, other line 0",r"line changed: \[\]"],"v_sync_real":[r"lost 0, other line 0",r"line changed: \[\]"],"v_sync_spec":[r"lost 0, other line 0",r"line changed: \[\]"],"v_sync_mixed":[r"lost 0",r"no line 0",r"line changed: \[\]"],
"v_keys_type":[r"typed in preview +text unchanged: True \| modified: 0",r"typed at covered editor +text unchanged: True \| modified: 0",r"switch to c.txt +focus: Scintilla \| preview: False",r"back to a.md +focus: Chrome",r"window re-activated +focus: Chrome",r"preview closed +focus: Scintilla"],
"v_keys_short":[r"PageDown scrolls page +665",r"Ctrl\+Tab +tab: c.txt",r"Ctrl\+PageUp +tab: b.md",r"Alt\+F +in menu: True",r"Alt tapped +in menu: True",r"Ctrl\+F +preview: False \| dialogs: \['Find'\]",r"F3 +preview: False",r"Ctrl\+G +preview: False",r"toggles +preview: False",r"and back +preview: True"],
"v_keys_edit":[r"(?s)(text unchanged: True \| preview: True.*?){8}",r"Duplicate \(menu\) +preview: False \| line duplicated: True",r"Bold \(menu\) +preview: False \| '\*\*hello\*\*",r"Ctrl\+W .*'Save'"],
"v_edit_short":[r"\(\*\*some\*\* words",r"\(\*some\* words",r"\(~~some~~ words",r"\(`some` words",r"'> \(some",r"'```\\n\(some",r"\(\[some\]\(\) words",r"'- \[ \] \(some",r"\| long cell \| x   \|",r"not in a table",r"outline +True"],
"v_edit_tab":[r"shell pipe in fence +'# D\\n\\n```sh\\ncat log\\t \| grep x",r"prose with a pipe +'Use a\\t \| b here",r"surplus cell kept .*\| 3 \|",r"shift\+tab +.*caret line 3 col 3",r"last cell adds row .*\|     \|     \|"],
"v_edit_enter":[r"diff line in fence +'```diff\\n- old line\\n\\n```",r"9 with nested +'8. a\\n9. \\n10. b\\n    - n\\n\\n    para",r"1. 1. 1. style +'1. a\\n1. \\n1. b\\n1. c",r"split item +'- one \\n- two"],
"v_edit_paste":[r"url over selection +'click \[here\]\(https://example.com/x\) now",r"Edit > Paste +'click \[here\]",r"in a code fence +'```\\ncurl https://example.com/x"],
"v_misc_nowv":[r"0x80070002",r"(?s)(overlay False \| bars back: True \| focus Scintilla.*?){2}",r"'lastMode': 'raw'"],
"v_misc_status":[r"in section .*u203a Second level",r"txt file +Normal text file",r"one word +1 word "],"v_misc_statsoff":[r"stats off +(Normal text file|User Defined language file)",r"after message +(Normal text file|User Defined language file)"],
"v_misc_ansi":[r"toc .*\[\\xdcber\]\(#\\xfcber\)",r"Tab 2 .*caret 3 3",r"bold .*\*\*Gr\\xfc\\xdfe\*\*",r"format +'- \\xe4\\r\\n\\r\\n# \\xdcberschrift\\r\\n\\r\\ntext"],
"v_misc_exc":[r"dialogs +\[\]",r"2 issue\(s\)",r"nope.md - file not found"],"v_misc_perf":[r"1500 headings\) +0\.0",r"check links +0\.0",r"format document +0\.0"],
"v_set_dialog":[r"tab order +\[1001, 1002, 1003, 1004, 1005, 1006, 1, 2",r"does not exist",r"OK without changes +preview still open: True",r"applied live +bg rgb\(1, 2, 3\) \| preview True",r"startup=source +preview: False",r"rendered/raw +preview: True",r"last/rendered +preview: True",r"last/raw +preview: False"],
"v_set_export":[r"a.html +\['src=\"img/a%20b.png\"'.*base: False \| sourcepos: False \| local path in file: False",r"b.html +\['src=\"\.\./img/a%20b.png\"'.*base: False \| sourcepos: False \| local path in file: False"],
"v_set_saveas":[r"saved as new.md +1 preview: True \| 'New one",r"closed it +preview: True \| 'Doc"],"v_more_big":[r"shown after +[0-4]\.",r"small file +Small"],"v_more_net":[r"\['l', True, 40\], \['i', True, 40\], \['lan', True, 40\], \['d', True, 40\], \['gh', True, 288\]"],
"v_more_outline":[r"new line +before True after True",r"source: jump to +## S10",r"preview: jump to +\['S3', 8\]",r"back in source at +## S3"],"v_more_undo":[r"caret line/col +11 4",r"bookmarks at \[2, 11\]",r"one undo restores +True",r"undo +True"],
"v_more_print":[r"edge://print/"],"v_more_copy":[r"StartFragment-->"],"v_more_apply":[r"wrong 0 \| undo wrong 0 \| second format changed 0"],
"v_crash":[r"killed renderer .*page back: True",r"killed browser .*page back: True",r"then reopened Doc",r"resized at once +True"],
"v_tool":[r"toolbar Find +preview: False \['Find'\]",r"toolbar Undo +preview: False \| undone: True",r"Ctrl\+Q while .*unchanged: True",r"another plugin +preview: False \| applied: True"],
"n_test_bars":[r"raw view, scrollbar styles: VH",r"preview on: -- ",r"preview off: VH",r"switched to b.txt: V-",r"2nd view: main V- second VH"],
"v_mermaid_kinds":[r"(?s)(svg \d+x\d+ pos=.*?){21}",r"leftovers in body +0"],"v_mermaid_error":[r"broken ones stay code +\['flowchart TD\\n  A -->', 'nonsense here'\]",r"library loaded: False"],
"v_mermaid_scroll":[r"\[\(2.5, True\), \(0.05, True\), \(0.12, True\), \(0.3, True\), \(1.2, True\)\]",r"moved by 0"],"v_mermaid_print":[r"drawn by then 8 of 8",r"dialogs opened +1"],"v_mermaid_theme":[r"light +page rgb\(255, 255, 255\)",r"dark +page rgb\(31, 31, 31\)"],"v_mermaid_tabs":[r"\('a', 'A', 1\), \('b', 'B', 2\), \('c', 'C', 0\)"],
}
ok=bad=0; only=os.environ.get('NMF_ONLY',''); E={k:v for k,v in E.items() if re.search(only,k)}
for f,rx in E.items():
    p=os.path.join(d,f+".txt"); t=open(p,encoding="utf-8",errors="replace").read() if os.path.exists(p) else ""
    for r in rx:
        if re.search(r,t): ok+=1
        else: bad+=1; print("MISSING",f,r); print("   ",t[:700].replace("\n","\n    ")) if t else print("    no output file")
extra=[x for x in os.listdir(d) if x[:-4] not in E]; print("checks ok",ok,"failed",bad,"| files without checks",extra)
sys.exit(1 if bad else 0)

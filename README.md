# npp-markdown-features

[![Latest release](https://img.shields.io/github/v/release/0langa/npp-markdown-features?sort=semver)](https://github.com/0langa/npp-markdown-features/releases/latest)
[![Windows Build](https://github.com/0langa/npp-markdown-features/actions/workflows/windows-build.yml/badge.svg)](https://github.com/0langa/npp-markdown-features/actions/workflows/windows-build.yml)
[![License: GPL-3.0](https://img.shields.io/github/license/0langa/npp-markdown-features)](LICENSE)
![Platform: Windows x64, x86 and ARM64](https://img.shields.io/badge/platform-Windows%20x64%20%7C%20x86%20%7C%20ARM64-blue)

An all-in-one Markdown plugin for Notepad++ — rendering, navigation, editing assistance, tables, links, export, and cleanup in a single native plugin with one menu and one settings file.

Version **1.2.0** · Windows x64, x86 and ARM64 · GPL-3.0 · requires the Microsoft Edge WebView2 Runtime (preinstalled on Windows 11).

## Finding text and editing in preview

The rendered view is for reading. Use `Ctrl+Shift+M` to switch to the Markdown source for editing and again to return to the preview.

Find (`Ctrl+F`), Replace (`Ctrl+H`), Find Next/Previous (`F3` / `Shift+F3`) and Go to... (`Ctrl+G`) reveal the source so you can see the exact place, including Markdown syntax. Other Notepad++ shortcuts, such as `Ctrl+S`, `Ctrl+Tab` or `Ctrl+W`, work in the preview as usual.

Typing or an editing shortcut never changes the hidden source. An editing command from the menu or toolbar switches to the source first, so you see what it does.

## The ten features

1. **Rendered Markdown view** — toggle between raw editing and a rendered GitHub-flavored view right in the editor area (toolbar button, menu, `Ctrl+Shift+M`). Tables, task lists, strikethrough, autolinks, footnotes, local images. Scroll sync keeps your reading position in both directions. Web links open in your browser, links to files open in Notepad++ (pictures, PDFs and office documents in their own app), and links to headings scroll there. Page scripts are always disabled and links never run a program, so a Markdown file cannot do anything by itself.
2. **Document Outline panel** (`Ctrl+Shift+O`) — docked heading tree with live updates while you type, a filter box, and click-to-jump that also scrolls the rendered view. ATX and setext headings; visibility persists across restarts; follows the Notepad++ dark mode.
3. **Smart list editing** — Enter continues bullets, numbered lists (incl. zero-padded and `1)` styles), task items, and blockquotes; Enter on an empty item ends the list; ordered lists renumber automatically on insertion, and lists written as `1. 1. 1.` stay that way; `Renumber List` fixes any list on demand, nested content included; `Toggle Task Checkbox` (`Ctrl+Shift+X`) checks/unchecks/converts, selections included.
4. **Table tools** — `Format Table` (`Ctrl+Alt+Shift+T`) pretty-prints with alignment-aware padding (escaped pipes and UTF-8 widths handled) and scaffolds new tables from a lone header line; Tab/Shift+Tab hop between cells with reformatting on the way; Tab in the last cell appends a row; insert/delete columns; cycle column alignment.
5. **Formatting commands** — Bold, Italic and Strikethrough (`Ctrl+Alt+Shift+B/I/S`) and Inline Code (`Ctrl+Alt+C`) toggles that operate on the selection or word at the caret and unwrap when already applied; heading level up/down; blockquote toggle (`Ctrl+Alt+Q`); code fence insertion (`Ctrl+Alt+Shift+C`). The plugin menu is grouped into Format / Lists / Table / Links / Export submenus.
6. **Link & image tooling** — paste a URL over selected text to create `[text](url)`; Insert Link (`Ctrl+Alt+Shift+L`) / Insert Image scaffolds; Follow Link (`Ctrl+Alt+G`) opens URLs in the browser, jumps to `#anchors`, and opens relative file links in Notepad++ (reference links, `file.md#heading` and `%20` decoding included); Check Links reports every broken local file link or anchor with line numbers.
7. **Export & copy** — Export HTML writes a standalone styled document; Copy as HTML puts real `HTML Format` data on the clipboard for rich pasting into Word/Outlook/mail; Print Rendered View opens the WebView2 print dialog (print or save as PDF).
8. **TOC & document cleanup** — Insert/Update TOC maintains a marker-delimited table of contents with GitHub's anchors in any language; Format Document normalizes trailing whitespace (hard breaks preserved), blank lines, bullet markers, spacing around headings/fences, and reformats every table — without changing how the document renders, and never touching code, raw HTML or front matter. Both are idempotent, undo in one step, and keep the caret and bookmarks in place.
9. **Live stats & breadcrumb** — word count, characters, reading time, and the current heading path in the left part of the status bar as you type and move; selection-aware; YAML frontmatter and code excluded from counts; can be switched off. Frontmatter renders as a tidy collapsible block instead of broken markup.
10. **Rendered-view polish** — syntax highlighting via embedded highlight.js, Mermaid flowcharts and diagrams rendered offline with page scripts disabled, light/dark/auto themes, an optional custom CSS file, and Ctrl+wheel zoom that persists across sessions.

All editing assists apply only to Markdown files (configurable extensions), group as single undo actions, and can be switched off via the `Smart Typing` menu toggle.

## Install

1. Close Notepad++.
2. Download the zip that matches your Notepad++ from the [**Releases** page](https://github.com/0langa/npp-markdown-features/releases/latest): `win-x64` for the 64-bit version, `win-x86` for the 32-bit version, `win-arm64` for the ARM64 version. `? > Debug Info...` in Notepad++ shows which one you have.
3. Copy `NppMarkdownFeatures.dll` from the zip into the `plugins\NppMarkdownFeatures\` folder of your Notepad++ (create the folder if needed). Notepad++ is usually in `C:\Program Files\Notepad++`, the 32-bit version in `C:\Program Files (x86)\Notepad++`.
4. Start Notepad++ — you'll find everything under `Plugins > Markdown Features`.

WebView2 profile data is stored under `%LOCALAPPDATA%\NppMarkdownFeatures\WebView2`; settings live in the Notepad++ plugin config directory as `NppMarkdownFeatures\settings.json`.

## Settings

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/settings-dark.png">
  <img alt="The settings window of Markdown Features" src="docs/images/settings-light.png" width="560">
</picture>

`Plugins > Markdown Features > Settings...` opens a window with every setting of the plugin. Changes take effect at once, and the window can stay open beside the editor.

- **Files** — how Markdown files open when Notepad++ starts (last used view, source or preview), and which file extensions count as Markdown.
- **Preview** — theme (follow Windows, light or dark), zoom, and a CSS file of your own, which is read again whenever you come back to this window.
- **Typing in Markdown files** — continue lists with Enter, move through tables with Tab, paste web addresses as links. `Smart Typing` in the menu switches all three together.
- **Notepad++ window** — the document outline, and the word count, reading time and heading path in the status bar.

The window takes its colors from Notepad++, light or dark, and works with the keyboard and with screen readers. `Settings file` shows the JSON file behind it in the Explorer.

All shortcuts can be changed under `Settings > Shortcut Mapper... > Plugin commands`.

## Build

Requirements: Windows, CMake, Ninja, NuGet CLI, Visual Studio C++ build tools (x64/x86, or ARM64 for that version), WebView2 Runtime.

```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Configuration Release     # build + unit tests
powershell -ExecutionPolicy Bypass -File .\scripts\package.ps1 -Configuration Release   # release zip in dist\
powershell -ExecutionPolicy Bypass -File .\scripts\install-local.ps1 -Configuration Release
```

The scripts build the x64 version. Add `-Architecture x86` or `-Architecture arm64` for the others. The unit tests of the ARM64 version only run on an ARM64 PC, so elsewhere they are skipped.

Dependencies are pinned and fetched at configure time: [cmark-gfm](https://github.com/github/cmark-gfm) (parsing/rendering), [nlohmann/json](https://github.com/nlohmann/json) (settings), and the WebView2 SDK (NuGet). [highlight.js](https://github.com/highlightjs/highlight.js) 11.9.0 and [Mermaid](https://github.com/mermaid-js/mermaid) 13.0.0 are vendored under `third_party/` and embedded in the plugin; Mermaid diagrams render without a network connection.

## Changelog

See [CHANGELOG.md](CHANGELOG.md) for the full version history.

## License

[GPL-3.0](LICENSE) from version 1.2.0 on. Versions up to 1.1.1 stay under the MIT License, and so do two contributions by [@soft4rum](https://github.com/soft4rum). Whatever the plugin writes into exported pages and copied HTML may be used for anything, without conditions. [NOTICE.md](NOTICE.md) has the exact words.

Bundled highlight.js is BSD-3-Clause and Mermaid is MIT; cmark-gfm is MIT/BSD-style. The release zip contains the license texts of all bundled libraries in `THIRD-PARTY-LICENSES.txt`.

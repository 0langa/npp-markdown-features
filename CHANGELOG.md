# Changelog

All notable changes to this project are documented here. The format is based on
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project adheres to
[Semantic Versioning](https://semver.org/spec/v2.0.0.html).

The 1.0.0 release completes the ten planned features, each shipped and verified as its
own release. Every version was unit-tested and live-verified against a real Notepad++
instance before tagging.

## [1.2.0] — unreleased

### Changed

- **New settings window** with every setting in one place, including those that were only in
  the settings file: continuing lists, Tab in tables, pasting web addresses as links and the
  zoom of the preview. The document outline can be switched there as well. Changes take
  effect at once, and the window can stay open beside the editor. A CSS file that has
  changed is read again when you come back to the window. It has the colors of Notepad++,
  light or dark. Existing settings are kept.
- The Markdown extensions may also be separated by semicolons or spaces, and `*.md` works
  like `.md`.
- **The license is now GPL-3.0**, the one Notepad++ has. Versions up to 1.1.1 stay under the
  MIT License. Exported pages and copied HTML may be used for anything, see
  [NOTICE.md](NOTICE.md).

## [1.1.1] — 2026-12-25

### Added

- **32-bit (x86) and ARM64 versions** for the 32-bit and the ARM64 Notepad++, with the same
  features.

### Fixed

- The preview no longer jumps to the top for a moment each time a document with Mermaid
  diagrams is refreshed.
- The preview no longer creeps down by a pixel on each refresh when there are pictures above
  the visible part.

## [1.1.0] — 2026-12-24

### Added

- **Mermaid diagrams** in the preview and in printouts, drawn without a network connection.
  Exported HTML shows a diagram's source text. Thanks to
  [@soft4rum](https://github.com/0langa/npp-markdown-features/pull/7).

### Security

- Follow Link no longer runs anything. Links to programs and scripts, `file:///` links
  included, open as text in Notepad++. Links that start another app and links to files on
  other computers ask first.
- A Markdown file can no longer open web pages by itself with a
  `<meta http-equiv="refresh">` tag, and pictures on foreign network shares are not loaded.

### Changed

- **New shortcuts** where Notepad++ already used the old ones, so they never worked: Bold
  `Ctrl+Alt+Shift+B`, Italic `Ctrl+Alt+Shift+I`, Strikethrough `Ctrl+Alt+Shift+S`, Insert
  Code Fence `Ctrl+Alt+Shift+C`, Insert Link `Ctrl+Alt+Shift+L`, Format Table
  `Ctrl+Alt+Shift+T`.
- The preview is strictly read-only. Typing and editing shortcuts no longer change the hidden
  source; editing commands from the menu or toolbar switch to the source first.
- Notepad++ shortcuts now work while the preview has the focus, not only `Ctrl+W`, search and
  the preview toggle. The page keeps the keys for scrolling, copying, zoom and printing. Go to
  Line and bookmark navigation reveal the source.
- Word count and heading path moved to the wide left part of the status bar, where they are
  no longer cut off. They can be switched off in the settings.
- Settings has a choice for how Markdown files open: last used view, source or preview.
  Switching views no longer overwrites it.
- The plugin no longer needs the Visual C++ Redistributable, and the release zip contains the
  license texts of the bundled libraries.

### Fixed

Preview

- Local images load, including those with spaces or umlauts in their path.
- Links to headings, footnotes and other files work. Files open in Notepad++, at the linked
  heading; pictures, PDFs and office documents in their own app.
- Links that open a new window, `Ctrl`+click and middle click go to the browser instead of a
  bare window.
- The reading position survives switching between source and preview at any place in the
  document.
- Very large files no longer show the previous document, and going back no longer brings up
  another file's page.
- The editor's scrollbars no longer show next to the preview's own. Thanks to
  [@soft4rum](https://github.com/0langa/npp-markdown-features/pull/6).
- Without the WebView2 Runtime the editor comes back after the error message instead of
  staying behind an empty panel. After a crash of the WebView2 process the page loads again.
- A custom CSS file that is not saved as UTF-8 no longer breaks the preview.

Editing

- Format Document no longer changes how a document renders. It used to turn `* * *` into a
  list item, edit code in nested or indented code blocks, and merge neighbouring lists.
- Formatting a table keeps cells beyond the header's last column instead of deleting them.
- `Tab` only acts in real tables. It used to rewrite any line with a `|`, even in code.
- Pasting a URL over selected text creates a link again.
- `Enter` no longer continues "lists" inside code blocks.
- Renumbering a list keeps nested content attached when a number gains or loses a digit.
- Insert/Update TOC no longer adds a blank line at the end of the file each time.
- Insert/Update TOC and Format Document keep the caret, bookmarks and folds in place, and
  work in ANSI files with special characters.

Outline, table of contents, links and export

- Headings in any language get the same anchors as on GitHub ("Über uns" is `#über-uns`),
  and so do repeated headings.
- YAML front matter no longer shows up as a heading.
- The outline keeps its scroll position while you type.
- Check Links no longer reports repeated headings, `tel:` links or links inside code, copes
  with malformed links, and is fast in long documents.
- Exported HTML no longer contains the local folder path, which broke its links to headings.
  Relative images keep working when you export to another folder.

Settings

- The dialog supports the `Tab` key, high-DPI displays and dark mode, and has a Browse button
  for the CSS file. Pressing OK no longer closes the preview.

## [1.0.2] — 2026-12-19

### Fixed

- Find, Replace and search navigation now reveal the Markdown source before Notepad++ selects a match. Use `Ctrl+Shift+M` to return to the rendered view.
- `Ctrl+W` now reaches Notepad++ when the preview has focus, including the usual prompt for unsaved changes. The configured preview toggle also works from the focused preview.

Thanks to [@mshakirDr](https://github.com/0langa/npp-markdown-features/issues/3) for reporting both problems.

## [1.0.1] — 2026-09-22

Packaging release for Notepad++ Plugins Admin. No feature or behaviour change.

- The DLL now carries a Windows version resource (1.0.1.0). Plugins Admin requires the
  DLL file version to match the listed version.
- The release zip now holds `NppMarkdownFeatures.dll` at its root, the layout Plugins
  Admin installs from. Manual install: copy that DLL into `plugins\NppMarkdownFeatures\`.
- `scripts/package.ps1` refuses to package a DLL whose file version differs from the
  project version.

## [1.0.0] — 2026-07-06

Rendered-view polish — the tenth and final planned feature.

- **Syntax highlighting** in fenced code blocks via an embedded highlight.js (11.9.0,
  vendored, no CDN or network). It is injected host-side, so page scripts stay disabled
  and Markdown content can never run its own JavaScript.
- **Themes** — auto (follow system), light, or dark, selectable in Settings; highlight
  colors follow the theme.
- **Custom CSS** — point Settings at your own stylesheet; it applies to both the rendered
  view and HTML exports.
- **Zoom persistence** — Ctrl+wheel zoom in the preview is remembered across sessions.

## [0.9.0] — 2026-07-06

Live stats, heading breadcrumb, and frontmatter awareness.

- Word count, character count, and reading time in the status bar, updating as you type
  and move; selection-aware. YAML frontmatter and code are excluded from counts.
- Current heading path shown as a breadcrumb.
- YAML frontmatter renders as a tidy collapsible block instead of broken markup.

## [0.8.0] — 2026-07-06

TOC generation and document cleanup.

- Insert/Update TOC maintains a marker-delimited table of contents with GitHub-style slugs.
- Format Document normalizes trailing whitespace (hard breaks preserved), blank lines,
  bullet markers, spacing around headings and fences, and reformats every table — never
  touching fenced code. Idempotent, single-undo.

## [0.7.0] — 2026-07-06

Export and copy as HTML.

- Export HTML writes a standalone, styled document.
- Copy as HTML places real `HTML Format` (CF_HTML) data on the clipboard for rich pasting
  into Word, Outlook, and mail.
- Print Rendered View opens the WebView2 print dialog (print or save as PDF).

## [0.6.0] — 2026-07-06

Link and image tooling.

- Paste a URL over selected text to create `[text](url)`.
- Insert Link (`Ctrl+Alt+L`) and Insert Image scaffolds.
- Follow Link (`Ctrl+Alt+G`) opens URLs in the browser, jumps to `#anchors`, and opens
  relative file links in Notepad++ (reference links and `%20` decoding included).
- Check Links reports every broken local file link or anchor with line numbers.

## [0.5.0] — 2026-07-06

Formatting commands and grouped menus.

- Bold / Italic / Strikethrough / Inline Code toggles (`Ctrl+Alt+B/I/U/C`) that operate
  on the selection or the word at the caret and unwrap when already applied.
- Heading level up/down, blockquote toggle (`Ctrl+Alt+Q`), and code fence insertion
  (`Ctrl+Alt+F`).
- The plugin menu is grouped into Format / Lists / Table / Links / Export submenus.

## [0.4.0] — 2026-07-06

Table tools.

- Format Table (`Ctrl+Shift+T`) pretty-prints with alignment-aware padding (escaped pipes
  and UTF-8 widths handled) and scaffolds a new table from a lone header line.
- Tab / Shift+Tab hop between cells with reformatting; Tab in the last cell appends a row.
- Insert/delete columns and cycle column alignment.

## [0.3.0] — 2026-07-06

Smart list and checkbox editing.

- Enter continues bullets, numbered lists (including zero-padded and `1)` styles), task
  items, and blockquotes; Enter on an empty item ends the list.
- Ordered lists renumber automatically on insertion; Renumber List fixes any block on demand.
- Toggle Task Checkbox (`Ctrl+Shift+X`) checks / unchecks / converts, selections included.

## [0.2.0] — 2026-07-06

Document Outline panel (`Ctrl+Shift+O`).

- Docked heading tree with live updates while you type, a filter box, and click-to-jump
  that also scrolls the rendered view.
- ATX and setext headings; visibility persists across restarts; follows Notepad++ dark mode.

## [0.1.0] — 2026-07-06

Rendered Markdown view with block-level scroll sync (`Ctrl+Shift+M`).

- Toggle between raw editing and a rendered GitHub-flavored view in the editor area
  (toolbar button, menu, shortcut). Tables, task lists, strikethrough, autolinks, footnotes.
- Block-level scroll sync keeps reading position exact in both directions (word-wrap aware,
  `data-sourcepos` mapping with heading/ratio fallbacks).
- External links open in the browser; page scripts are always disabled, so a Markdown file
  can never run JavaScript.

[1.2.0]: https://github.com/0langa/npp-markdown-features/releases/tag/v1.2.0
[1.1.1]: https://github.com/0langa/npp-markdown-features/releases/tag/v1.1.1
[1.1.0]: https://github.com/0langa/npp-markdown-features/releases/tag/v1.1.0
[1.0.2]: https://github.com/0langa/npp-markdown-features/releases/tag/v1.0.2
[1.0.1]: https://github.com/0langa/npp-markdown-features/releases/tag/v1.0.1
[1.0.0]: https://github.com/0langa/npp-markdown-features/releases/tag/v1.0.0
[0.9.0]: https://github.com/0langa/npp-markdown-features/releases/tag/v0.9.0
[0.8.0]: https://github.com/0langa/npp-markdown-features/releases/tag/v0.8.0
[0.7.0]: https://github.com/0langa/npp-markdown-features/releases/tag/v0.7.0
[0.6.0]: https://github.com/0langa/npp-markdown-features/releases/tag/v0.6.0
[0.5.0]: https://github.com/0langa/npp-markdown-features/releases/tag/v0.5.0
[0.4.0]: https://github.com/0langa/npp-markdown-features/releases/tag/v0.4.0
[0.3.0]: https://github.com/0langa/npp-markdown-features/releases/tag/v0.3.0
[0.2.0]: https://github.com/0langa/npp-markdown-features/releases/tag/v0.2.0
[0.1.0]: https://github.com/0langa/npp-markdown-features/releases/tag/v0.1.0

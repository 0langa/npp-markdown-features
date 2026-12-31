# Architecture Notes

## Product Shape

`npp-markdown-features` should be a single Notepad++ plugin that collects Markdown-focused editing and viewing improvements behind one menu and one settings surface.

The first feature is a rendered/raw display toggle for Markdown files. Future features should be added as capabilities inside the same plugin unless they require a fundamentally separate lifecycle or dependency model.

## Notepad++ Integration Model

Expected integration points:

- Native C++ Notepad++ plugin DLL
- Plugin menu commands under `Plugins > Markdown Features`
- Toolbar button for the primary rendered/raw toggle
- Optional keyboard shortcut via Notepad++ shortcut mapper
- Notepad++ and Scintilla notifications for buffer activation, file saves, and document changes

## Rendering Model

The preview never changes the document. Scintilla stays the source editor; the preview is
a WebView2 child window laid over its client area.

- `MarkdownRenderer` turns the buffer into one HTML document, on toggle, tab switch and save.
- `WebViewHost` serves it from memory at `http://0.0.0.1/<rendering>/<path of the file>`, an
  address that reaches no server. The page therefore has a normal URL: `#anchors` work, and
  relative images resolve to files next to the document. Only images, media, fonts and
  stylesheets are served, and nothing from foreign network shares.
- The number in the address counts renderings. Requests and clicks from an outdated page
  are ignored, which also covers the browser's Back command.
- Nothing on the page runs: scripts are disabled in WebView2, and a `sandbox` policy blocks
  forms and automatic redirects. Our own scripts (highlight.js, Mermaid, scroll sync) are
  injected with `ExecuteScript`, which is not affected.
- Links leave the page through `LinkController::OpenTarget`, the same code Follow Link uses.

Input while the preview is open:

- The page has the keyboard focus. Keys that are not for scrolling, copying, zoom or
  printing are posted to the host window, where Notepad++'s message loop matches them against
  its own shortcuts (`preview::BelongsToPage`).
- The Scintilla subclass drops keyboard input that still reaches the covered editor.
- The Notepad++ subclass sees menu, toolbar and shortcut commands first. Searching and
  jumping reveals the source; editing does so from the menu and is refused from the keyboard
  (`preview::NeedsSource`, `preview::EditsSource`).

## One Syntax Tree

`MarkdownDocument` parses with `cmark-gfm` (GitHub's CommonMark fork): `table`,
`strikethrough`, `tasklist` and `autolink` extensions plus footnotes. Preview, outline, TOC,
statistics, link check and the editing commands all read this tree, so they agree on what is
a heading, a table or code. `BlockMap` answers that per line.

- YAML front matter is fed to the parser as blank lines, which keeps all line numbers.
- Editing commands compute the new lines and hand them to `ScintillaApplyLines`, which
  changes only the lines that differ. Text is UTF-8 everywhere; `NppApi` converts for ANSI
  documents.
- Heading anchors follow GitHub's rules (`GithubSlug`). `src/core/WordCharacters.h` is
  generated from the Unicode data by `scripts/generate-word-characters.mjs`.

## Scroll Sync

`CMARK_OPT_SOURCEPOS` stamps every block element with
`data-sourcepos="startline:startcol-endline:endcol"`. The script in
`src/rendering/PreviewScript.h` collects the lines and heights where blocks start and end
and interpolates between them, so every scroll position has a source line and back.

- Source to preview: the first visible line (`SCI_DOCLINEFROMVISIBLE`) is scrolled to the top.
- Preview to source: a 250 ms timer records the line at the top of the page.
- A side that has not been scrolled since the switch returns to its exact position, and
  images or diagrams that load late do not move the text.
- Documents without any block fall back to the viewport ratio.

## Document Outline Panel

`OutlinePanel` (src/ui) is a docking-manager panel (right side by default)
holding a filter edit box and a heading tree:

- Registered lazily on first show via `NPPM_DMMREGASDCKDLG`; visibility is
  persisted in settings and restored on startup.
- Live updates: `SCN_MODIFIED` (insert/delete) debounces a 350 ms timer that
  re-parses the document once for outline and statistics; the tree is only rebuilt when a
  heading changed.
- Click or Enter jumps to the heading's document line; in rendered mode the
  WebView overlay is scrolled to the same source line instead of focusing the
  editor.
- Dark mode is handled by `NPPM_DARKMODESUBCLASSANDTHEME` on creation and on
  `NPPN_DARKMODECHANGED`.

## Settings Window

`SettingsWindow` (src/ui) keeps no settings of its own. It shows what the plugin returns and
hands every change to `ApplySettings` in `Plugin.cpp` at once, so the window, the menu and
the preview always agree.

- `SettingsPage` describes the rows. A new setting is one more call there and its effect in
  `ApplySettings`.
- `src/ui/kit` draws them: `Ui` is a small immediate-mode toolkit, `Canvas` draws with
  Direct2D and DirectWrite, and `Accessibility` tells screen readers through UI Automation
  what is on the page. It is a trimmed copy of the one in
  [NppThemes](https://github.com/0langa/npp-themes).
- Text fields are drawn too, but typing happens in a real edit control laid over them.
- The plugin reads the custom CSS file again whenever the window becomes active. The window
  hides and returns together with Notepad++ when that goes to the notification area.
- The background, text and accent colors come from Notepad++ in its dark mode
  (`NPPM_GETDARKMODECOLORS`) and from Windows otherwise. All others are derived from them.
- `NPPM_MODELESSDIALOG` keeps Notepad++ from taking Tab, Ctrl+C and the like for itself. Its
  message loop then drops letters typed outside a control, so the window fetches those in
  `WM_KEYDOWN`.
- Direct2D, DirectWrite, DWM and UI Automation are delay-loaded: the plugin needs them only
  once the window is opened.
- The unit tests draw the page into a bitmap and use it with clicks and keys.

## Open Questions

- Whether rendered/raw mode should be global across all Markdown buffers or remembered per buffer by default.
- Whether WebView2 should be a hard dependency or optional with a fallback message.
- How much CSS customization should be exposed in the first version.

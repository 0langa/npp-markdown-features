# License notes

Markdown Features is Copyright (c) 2026 0langa and licensed under the
[GNU General Public License, version 3](LICENSE).

## Exported pages and copied HTML

These contain small parts of the plugin: its styles (`kBaseCss` and `kDarkCss` in
`src/rendering/MarkdownRenderer.cpp`) and some markup, such as the block around front matter.
For them there is an additional permission under section 7 of the GNU General Public License,
version 3:

> You may use, copy, change and distribute whatever Markdown Features writes into exported
> pages and copied HTML for any purpose and without any conditions. You need not follow the
> terms of the GNU General Public License for it.

## Microsoft's WebView2 loader

The plugin contains the loader from Microsoft's WebView2 SDK. The SDK has a BSD license, but it
contains the loader only as a binary, so nobody can pass on the source code of it. For this there
is a second additional permission under section 7 of the GNU General Public License, version 3:

> If you modify Markdown Features, or any covered work, by linking or combining it with the
> WebView2 loader from Microsoft's WebView2 SDK (or a modified version of that loader), containing
> parts covered by the terms of the license of that SDK, the licensors of Markdown Features grant
> you additional permission to convey the resulting work.

## Parts under the MIT License

Versions up to 1.1.1 were published under the MIT License below and stay under it. So do two
changes contributed by [soft4rum](https://github.com/soft4rum):

- the preview of Mermaid diagrams
  ([pull request 7](https://github.com/0langa/npp-markdown-features/pull/7), commit c753ca8)
- the removal of the second scroll bar in the preview
  ([pull request 6](https://github.com/0langa/npp-markdown-features/pull/6), commit 08efc0e)

```text
MIT License

Copyright (c) 2026 0langa

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## Libraries

The libraries inside the plugin have licenses of their own. The release zip contains their texts
in `THIRD-PARTY-LICENSES.txt`.

#pragma once

namespace nmf {

// Injected into every preview page by the host; page scripts stay disabled.
//
// Maps between source lines and page positions. Every block contributes the
// line and height where it starts, and blocks without inner blocks also where
// they end. Both directions interpolate between those points, so a position
// between two blocks is as good as one inside a block.
inline constexpr wchar_t kPreviewScript[] = LR"JS(
window.nmfPreview = (() => {
  const PAD = 8;       // space kept above the line that is scrolled to
  let points = null;   // cached until the page's size changes
  let placed = null;   // where the host scrolled to

  function measure() {
    const page = document.documentElement;
    const key = page.scrollHeight + 'x' + page.clientWidth;
    if (points && points.key === key) return points;
    const flow = [{ line: 1, y: 0 }];
    const notes = [];  // footnotes render at the end, away from their source
    for (const el of document.querySelectorAll('[data-sourcepos]')) {
      const pos = /^(\d+):\d+-(\d+):(\d+)$/.exec(el.getAttribute('data-sourcepos'));
      const rect = el.getBoundingClientRect();
      if (!pos || +pos[1] < 1 || !rect.height) continue;
      const first = +pos[1];
      const end = Math.max(+pos[2] - (pos[3] === '0' ? 1 : 0), first) + 1;
      const top = rect.top + scrollY;
      const bottom = rect.bottom + scrollY;
      const inner = el.querySelector('[data-sourcepos]');
      if (el.closest('section.footnotes')) {
        if (!inner) notes.push({ first, end, top, bottom });
        continue;
      }
      for (const point of inner ? [{ line: first, y: top }] : [{ line: first, y: top }, { line: end, y: bottom }]) {
        const last = flow[flow.length - 1];
        if (point.line >= last.line && point.y >= last.y) flow.push(point);
      }
    }
    points = { key, flow, notes };
    return points;
  }

  function between(value, a, b, from, to) {
    return b && b[from] > a[from] ? a[to] + (value - a[from]) / (b[from] - a[from]) * (b[to] - a[to]) : a[to];
  }

  function lineAt(y) {
    const { flow, notes } = measure();
    const note = notes.filter((n) => n.top <= y).pop();
    if (note) return Math.min(note.first + (y - note.top) / (note.bottom - note.top) * (note.end - note.first), note.end - 0.01);
    if (flow.length < 2) return -1;
    let i = flow.length - 1;
    while (i > 0 && flow[i].y > y) --i;
    return between(y, flow[i], flow[i + 1], 'y', 'line');
  }

  function room() {
    return Math.max(1, document.documentElement.scrollHeight - innerHeight);
  }

  function heightOf(line, ratio) {
    const { flow, notes } = measure();
    let i = flow.length - 1;
    while (i > 0 && flow[i].line > line) --i;
    const written = line <= flow[1].line ? 0 : between(line, flow[i], flow[i + 1], 'line', 'y');
    // A footnote is written in one place and shown in another; stay near.
    const note = notes.find((n) => line >= n.first && line < n.end);
    if (!note) return written;
    const shown = note.top + (line - note.first) / (note.end - note.first) * (note.bottom - note.top);
    const near = ratio * room();
    return Math.abs(shown - near) < Math.abs(written - near) ? shown : written;
  }

  function target(line, ratio) {
    const known = line >= 1 && measure().flow.length > 1;
    return Math.min(room(), known ? Math.max(0, heightOf(line, ratio) - PAD) : ratio * room());
  }

  // When something above the visible part changes its height, the browser
  // scrolls along by itself. The page then still shows the same line.
  function untouched() {
    return placed !== null
      && (Math.abs(scrollY - placed.y) < 2 || Math.abs(scrollY - target(placed.line, placed.ratio)) < 2);
  }

  function place(line, ratio) {
    scrollTo({ top: target(line, ratio), behavior: 'instant' });
    placed = { y: scrollY, line, ratio };
  }

  return {
    place,
    // Images and diagrams move content when they arrive; stay on the same
    // line unless the reader has scrolled.
    settle() {
      points = null;
      if (untouched()) place(placed.line, placed.ratio);
    },
    capture() {
      if (untouched()) return { line: placed.line, ratio: placed.ratio };
      return { line: lineAt(scrollY + PAD + 1), ratio: Math.min(1, scrollY / room()) };
    },
  };
})();
)JS";

// Replaces Mermaid code blocks with their diagrams, once the library itself has
// been injected. A diagram with a mistake in it stays visible as code.
inline constexpr wchar_t kDiagramScript[] = LR"JS(
(async () => {
  try {
    const rgb = getComputedStyle(document.body).backgroundColor.match(/\d+/g);
    const luminance = rgb && rgb.length >= 3
      ? (0.2126 * Number(rgb[0]) + 0.7152 * Number(rgb[1]) + 0.0722 * Number(rgb[2]))
      : 255;
    mermaid.initialize({
      startOnLoad: false,
      securityLevel: 'strict',
      suppressErrorRendering: true,
      theme: luminance < 128 ? 'dark' : 'default'
    });
    const blocks = Array.from(document.querySelectorAll('pre code.language-mermaid'));
    await Promise.all(blocks.map(async (code, index) => {
      const pre = code.closest('pre');
      if (!pre) return;
      try {
        const { svg, bindFunctions } = await mermaid.render(
          'nmf-mermaid-' + index,
          code.textContent || ''
        );
        const diagram = document.createElement('div');
        diagram.className = 'nmf-mermaid';
        const sourcepos = pre.getAttribute('data-sourcepos');
        if (sourcepos) diagram.setAttribute('data-sourcepos', sourcepos);
        diagram.innerHTML = svg;
        pre.replaceWith(diagram);
        if (bindFunctions) bindFunctions(diagram);
      } catch (error) {
        console.error('Unable to render Mermaid diagram', error);
      }
    }));
  } catch (error) {
    console.error('Mermaid rendering failed', error);
  } finally {
    nmfPreview.settle();
    window.chrome.webview.postMessage('diagrams drawn');
  }
})();
)JS";

}  // namespace nmf

#include "core/DocumentStats.h"
#include "core/HtmlExport.h"
#include "core/InlineFormatting.h"
#include "core/LinkTools.h"
#include "core/ListEditing.h"
#include "core/MarkdownViewFeature.h"
#include "core/TableEditing.h"
#include "core/TocGenerator.h"
#include "core/ScrollSync.h"
#include "core/SettingsStore.h"
#include "core/Strings.h"
#include "plugin/PreviewCommands.h"
#include "rendering/MarkdownRenderer.h"
#include "rendering/WebViewUserDataFolder.h"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace {

// Keep these checks active in Release builds, where assert is disabled.
using nmf::preview::NeedsSource;
using nmf::preview::Shortcut;
static_assert(Shortcut('W', true, false, false) == 41003);
static_assert(!NeedsSource(41003));  // Close must preserve the preview on Cancel.
static_assert(Shortcut('W', false, false, false) == 0);
static_assert(Shortcut('W', true, true, false) == 0);
static_assert(Shortcut('W', true, false, true) == 0);
static_assert(Shortcut('C', true, false, false) == 0);  // WebView text copy
static_assert(Shortcut('F', true, false, false) == 43001 && NeedsSource(43001));
static_assert(Shortcut('H', true, false, false) == 43003 && NeedsSource(43003));
static_assert(Shortcut(VK_F3, false, false, false) == 43002 && NeedsSource(43002));
static_assert(Shortcut(VK_F3, false, true, false) == 43010 && NeedsSource(43010));
static_assert(NeedsSource(43011) && NeedsSource(43054));
static_assert(!NeedsSource(43013));  // Find in Files does not select editor text.

void TestExtensionDetection() {
    const std::vector<std::wstring> extensions{L".md", L".markdown"};
    assert(nmf::EndsWithMarkdownExtension(L"C:\\tmp\\README.md", extensions));
    assert(nmf::EndsWithMarkdownExtension(L"C:\\tmp\\README.MD", extensions));
    assert(nmf::EndsWithMarkdownExtension(L"C:\\tmp\\notes.markdown", extensions));
    assert(!nmf::EndsWithMarkdownExtension(L"C:\\tmp\\notes.txt", extensions));
}

void TestSettingsDefaultsAndRoundTrip() {
    const auto path = std::filesystem::temp_directory_path() / L"nmf-settings-test.json";
    std::error_code ec;
    std::filesystem::remove(path, ec);

    nmf::SettingsStore store(path);
    auto settings = store.Load();
    assert(settings.schemaVersion == 1);
    assert(settings.markdownView.defaultMode == nmf::DisplayMode::Raw);
    assert(settings.markdownView.extensions.size() == 2);

    settings.markdownView.defaultMode = nmf::DisplayMode::Rendered;
    settings.markdownView.extensions = {L".md", L".mdown"};
    settings.markdownView.theme = L"dark";
    settings.markdownView.customCssPath = L"C:\\styles\\my.css";
    settings.markdownView.zoom = 1.5;
    store.Save(settings);

    auto loaded = store.Load();
    assert(loaded.markdownView.defaultMode == nmf::DisplayMode::Rendered);
    assert(loaded.markdownView.extensions.size() == 2);
    assert(loaded.markdownView.extensions[1] == L".mdown");
    assert(loaded.markdownView.theme == L"dark");
    assert(loaded.markdownView.customCssPath == L"C:\\styles\\my.css");
    assert(loaded.markdownView.zoom == 1.5);
    std::filesystem::remove(path, ec);
}

void TestMarkdownRender() {
    nmf::MarkdownRenderer renderer;
    const auto rendered = renderer.Render("# Title\n\n- one\n- two\n\n| A | B |\n| - | - |\n| 1 | 2 |\n\n```cpp\nint x = 1;\n```\n", L"C:\\tmp\\test.md");
    assert(rendered.bodyHtml.find("<h1 id=\"nmf-heading-title\" data-sourcepos=\"1:1-") != std::string::npos);
    assert(rendered.bodyHtml.find("one</li>") != std::string::npos);
    assert(rendered.bodyHtml.find("<table") != std::string::npos);
    assert(rendered.bodyHtml.find("language-cpp") != std::string::npos);
    assert(rendered.bodyHtml.find("<p data-sourcepos=") == std::string::npos);  // no loose paragraphs in this input
    assert(rendered.documentHtml.find("<base href=\"file:///C:/tmp/\">") != std::string::npos);
}

void TestMarkdownRenderSourcepos() {
    nmf::MarkdownRenderer renderer;
    const auto rendered = renderer.Render("# One\n\nParagraph here.\n\n> quote\n", L"");
    assert(rendered.bodyHtml.find("data-sourcepos=\"1:1-") != std::string::npos);
    assert(rendered.bodyHtml.find("<p data-sourcepos=\"3:1-") != std::string::npos);
    assert(rendered.bodyHtml.find("<blockquote data-sourcepos=\"5:1-") != std::string::npos);
}

void TestMarkdownRenderTaskListAndFootnotes() {
    nmf::MarkdownRenderer renderer;
    const auto tasks = renderer.Render("- [x] done\n- [ ] todo\n", L"");
    assert(tasks.bodyHtml.find("type=\"checkbox\"") != std::string::npos);
    assert(tasks.bodyHtml.find("checked") != std::string::npos);

    const auto notes = renderer.Render("Hi[^1]\n\n[^1]: A note\n", L"");
    assert(notes.bodyHtml.find("footnote") != std::string::npos);
}

void TestMarkdownRenderMermaid() {
    nmf::MarkdownRenderer renderer;
    const auto rendered = renderer.Render("```mermaid\nflowchart TD\n  A --> B\n```\n", L"");
    assert(rendered.bodyHtml.find("class=\"language-mermaid\"") != std::string::npos);
    assert(rendered.bodyHtml.find("flowchart TD") != std::string::npos);
    assert(rendered.bodyHtml.find("A --&gt; B") != std::string::npos);
}

void TestMarkdownOutline() {
    const auto outline = nmf::MarkdownOutline::Parse("# One\n\nText\n\n## Two\n\n```md\n# Ignored\n```\n\n# One\n");
    assert(outline.Headings().size() == 3);
    assert(outline.Headings()[0].anchorId == "nmf-heading-one");
    assert(outline.Headings()[1].anchorId == "nmf-heading-two");
    assert(outline.Headings()[2].anchorId == "nmf-heading-one-2");
    const auto heading = outline.HeadingAtOrBeforeLine(5);
    assert(heading);
    assert(heading->anchorId == "nmf-heading-two");
}

void TestMarkdownOutlineSetextAndInline() {
    const auto outline = nmf::MarkdownOutline::Parse("Setext Title\n============\n\nBody\n\nSecond\n------\n\n### Code `x` and *emph*\n");
    assert(outline.Headings().size() == 3);
    assert(outline.Headings()[0].level == 1);
    assert(outline.Headings()[0].line == 0);
    assert(outline.Headings()[0].text == "Setext Title");
    assert(outline.Headings()[1].level == 2);
    assert(outline.Headings()[1].line == 5);
    assert(outline.Headings()[2].text == "Code x and emph");
    assert(outline.Headings()[2].line == 8);
}

void TestHtmlEscape() {
    assert(nmf::EscapeHtmlText("<tag attr=\"&\">'") == "&lt;tag attr=&quot;&amp;&quot;&gt;&#39;");
}

void TestBlockScrollSync() {
    const auto outline = nmf::MarkdownOutline::Parse("# One\n\ntext\n\n## Two\n\nmore\n");
    const nmf::BlockScrollSyncStrategy sync;

    const auto target = sync.RawToRendered(outline, 5, 0.4);
    assert(target.sourceLine == 6.0);
    assert(target.anchorId == "nmf-heading-two");
    assert(target.ratio == 0.4);

    const nmf::ScrollTarget lineCaptured{0.9, "", 12.7};
    assert(sync.RenderedToRawLine(lineCaptured, outline) == 11);

    const nmf::ScrollTarget anchorOnly{0.9, "nmf-heading-two", -1.0};
    assert(sync.RenderedToRawLine(anchorOnly, outline) == 4);

    const nmf::ScrollTarget ratioOnly{0.9, "missing", -1.0};
    assert(sync.RenderedToRawLine(ratioOnly, outline) == -1);
}

void TestFeatureToggle() {
    bool hidden = false;
    int shown = 0;
    std::string html;
    nmf::ScrollTarget lastShownTarget{};
    nmf::MarkdownViewFeature feature(
        [](const nmf::ActiveDocument&) { return std::string("# Hello"); },
        [](const nmf::ActiveDocument&) { return 0.4; },
        [](const nmf::ActiveDocument&) { return nmf::ScrollTarget{0.55, "", 3.0}; },
        [](const nmf::ActiveDocument&) { return 0; },
        [&](HWND, const std::string& rendered, const std::wstring&, const nmf::ScrollTarget& scrollTarget) {
            ++shown;
            html = rendered;
            lastShownTarget = scrollTarget;
        },
        [&]() {
            hidden = true;
            return nmf::ScrollTarget{0.6, "nmf-heading-hello", 2.0};
        },
        [](const nmf::ActiveDocument&, const nmf::ScrollTarget&, const nmf::MarkdownOutline&) {},
        [](const std::wstring&) {});

    nmf::AppSettings settings;
    feature.LoadSettings(settings);
    nmf::ActiveDocument markdown{reinterpret_cast<HWND>(1), L"C:\\tmp\\a.md", true};
    nmf::ActiveDocument text{reinterpret_cast<HWND>(1), L"C:\\tmp\\a.txt", true};

    feature.OnDocumentChanged(markdown);
    assert(hidden);
    hidden = false;

    feature.OnCommand(nmf::PluginCommand::ToggleRenderedView, markdown);
    assert(feature.IsRenderedMode());
    assert(shown == 1);
    assert(html.find("Hello</h1>") != std::string::npos);
    assert(lastShownTarget.anchorId == "nmf-heading-hello");
    assert(lastShownTarget.sourceLine == 1.0);

    // Re-activating the same unchanged document must not re-render.
    feature.OnDocumentChanged(markdown);
    assert(shown == 1);

    // Saving re-renders the same document but keeps the rendered position.
    feature.OnFileSaved(markdown);
    assert(shown == 2);
    assert(lastShownTarget.sourceLine == 3.0);

    feature.OnDocumentChanged(text);
    assert(hidden);
}

void TestListItemParsing() {
    auto bullet = nmf::ParseListItem("  - item text");
    assert(bullet && !bullet->isOrdered && !bullet->isTask && !bullet->isQuote);
    assert(bullet->indent == "  ");
    assert(bullet->bulletChar == '-');
    assert(bullet->content == "item text");

    auto ordered = nmf::ParseListItem("12) content");
    assert(ordered && ordered->isOrdered);
    assert(ordered->orderedNumber == 12);
    assert(ordered->orderedDelimiter == ')');

    auto task = nmf::ParseListItem("* [x] done");
    assert(task && task->isTask && task->taskChecked);
    assert(task->bulletChar == '*');
    assert(task->content == "done");

    auto quote = nmf::ParseListItem("> quoted");
    assert(quote && quote->isQuote);
    assert(quote->quotePrefix == "> ");
    assert(quote->content == "quoted");

    auto nestedQuote = nmf::ParseListItem("> > deep");
    assert(nestedQuote && nestedQuote->quotePrefix == "> > ");

    assert(!nmf::ParseListItem("plain text"));
    assert(!nmf::ParseListItem("-not a list"));
    assert(!nmf::ParseListItem("1.also not"));
    assert(!nmf::ParseListItem(""));
    // "[x]" without trailing space boundary is content, not a task box.
    auto notTask = nmf::ParseListItem("- [x]y");
    assert(notTask && !notTask->isTask);
}

void TestListContinuation() {
    auto bullet = nmf::ContinuationForLine("- item");
    assert(bullet && !bullet->terminate && bullet->prefix == "- ");

    auto nested = nmf::ContinuationForLine("    * sub");
    assert(nested && nested->prefix == "    * ");

    auto ordered = nmf::ContinuationForLine("3. step");
    assert(ordered && ordered->prefix == "4. ");

    auto padded = nmf::ContinuationForLine("09. step");
    assert(padded && padded->prefix == "10. ");
    auto padded2 = nmf::ContinuationForLine("01. step");
    assert(padded2 && padded2->prefix == "02. ");

    auto paren = nmf::ContinuationForLine("1) step");
    assert(paren && paren->prefix == "2) ");

    auto task = nmf::ContinuationForLine("- [x] done");
    assert(task && task->prefix == "- [ ] ");

    auto quote = nmf::ContinuationForLine("> words");
    assert(quote && quote->prefix == "> ");

    auto emptyItem = nmf::ContinuationForLine("- ");
    assert(emptyItem && emptyItem->terminate);
    auto emptyTask = nmf::ContinuationForLine("- [ ] ");
    assert(emptyTask && emptyTask->terminate);
    auto emptyQuote = nmf::ContinuationForLine("> ");
    assert(emptyQuote && emptyQuote->terminate);

    assert(!nmf::ContinuationForLine("plain paragraph"));
    assert(!nmf::ContinuationForLine(""));
}

void TestToggleTaskCheckbox() {
    assert(nmf::ToggleTaskCheckbox("- [ ] todo") == "- [x] todo");
    assert(nmf::ToggleTaskCheckbox("- [x] done") == "- [ ] done");
    assert(nmf::ToggleTaskCheckbox("- [X] DONE") == "- [ ] DONE");
    assert(nmf::ToggleTaskCheckbox("  1. [ ] ordered") == "  1. [x] ordered");
    assert(nmf::ToggleTaskCheckbox("- plain item") == "- [ ] plain item");
    assert(nmf::ToggleTaskCheckbox("  plain text") == "  - [ ] plain text");
    assert(nmf::ToggleTaskCheckbox("") == "- [ ] ");
}

void TestRenumberListBlock() {
    const std::vector<std::string> input{
        "1. one",
        "5. two",
        "2. three",
        "   1. nested a",
        "   7. nested b",
        "9. four",
    };
    const auto result = nmf::RenumberListBlock(input);
    assert(result[0] == "1. one");
    assert(result[1] == "2. two");
    assert(result[2] == "3. three");
    assert(result[3] == "   1. nested a");
    assert(result[4] == "   2. nested b");
    assert(result[5] == "4. four");

    // Starting number is preserved; padding respected.
    const auto offset = nmf::RenumberListBlock({"4. a", "9. b"});
    assert(offset[0] == "4. a");
    assert(offset[1] == "5. b");
    const auto padded = nmf::RenumberListBlock({"01. a", "07. b"});
    assert(padded[0] == "01. a");
    assert(padded[1] == "02. b");

    // Mixed content and tasks survive.
    const auto mixed = nmf::RenumberListBlock({"1. [x] done", "4. [ ] todo", "- bullet", "3. restart"});
    assert(mixed[0] == "1. [x] done");
    assert(mixed[1] == "2. [ ] todo");
    assert(mixed[2] == "- bullet");
    assert(mixed[3] == "3. restart");
}

void TestTableParsingAndFormatting() {
    const std::vector<std::string> lines{
        "| Name | Value |",
        "| :-- | --: |",
        "| a | 1 |",
        "| longer cell | 22 |",
    };
    const auto span = nmf::FindTableBlock(lines, 2);
    assert(span && span->firstLine == 0 && span->lastLine == 3 && span->hasDelimiter);

    const auto table = nmf::ParseTable(lines);
    assert(table);
    assert(table->header.size() == 2);
    assert(table->header[0] == "Name");
    assert(table->alignments[0] == nmf::TableAlignment::Left);
    assert(table->alignments[1] == nmf::TableAlignment::Right);
    assert(table->rows.size() == 2);
    assert(table->rows[1][0] == "longer cell");

    const auto formatted = nmf::FormatTable(*table);
    assert(formatted.size() == 4);
    assert(formatted[0] == "| Name        | Value |");
    assert(formatted[1] == "| :---------- | ----: |");
    assert(formatted[2] == "| a           |     1 |");
    assert(formatted[3] == "| longer cell |    22 |");

    // Escaped pipes stay inside a cell.
    const auto cells = nmf::SplitTableRow("| a \\| b | c |");
    assert(cells.size() == 2);
    assert(cells[0] == "a \\| b");

    // Missing outer pipes still parse.
    const auto loose = nmf::SplitTableRow("one | two");
    assert(loose.size() == 2 && loose[0] == "one" && loose[1] == "two");
}

void TestTableColumnOps() {
    nmf::MarkdownTable table;
    table.header = {"A", "B"};
    table.alignments = {nmf::TableAlignment::None, nmf::TableAlignment::Right};
    table.rows = {{"1", "2"}, {"3", "4"}};

    nmf::InsertTableColumn(table, 0);
    assert(table.header.size() == 3);
    assert(table.header[1].empty());
    assert(table.rows[0].size() == 3 && table.rows[0][2] == "2");
    assert(table.alignments[2] == nmf::TableAlignment::Right);

    assert(nmf::DeleteTableColumn(table, 1));
    assert(table.header.size() == 2);
    assert(table.rows[0][1] == "2");

    nmf::CycleTableColumnAlignment(table, 0);
    assert(table.alignments[0] == nmf::TableAlignment::Left);
    nmf::CycleTableColumnAlignment(table, 0);
    assert(table.alignments[0] == nmf::TableAlignment::Center);
    nmf::CycleTableColumnAlignment(table, 0);
    assert(table.alignments[0] == nmf::TableAlignment::Right);
    nmf::CycleTableColumnAlignment(table, 0);
    assert(table.alignments[0] == nmf::TableAlignment::None);

    nmf::MarkdownTable single;
    single.header = {"only"};
    assert(!nmf::DeleteTableColumn(single, 0));
}

void TestTableCellGeometry() {
    const std::string formatted = "| Name        | Value |";
    const auto ranges = nmf::FormattedCellRanges(formatted);
    assert(ranges.size() == 2);
    assert(formatted.substr(ranges[0].start, ranges[0].end - ranges[0].start) == "Name       ");
    assert(formatted.substr(ranges[1].start, ranges[1].end - ranges[1].start) == "Value");

    assert(nmf::CellIndexForColumn("| a | b | c |", 3) == 0);
    assert(nmf::CellIndexForColumn("| a | b | c |", 6) == 1);
    assert(nmf::CellIndexForColumn("| a | b | c |", 11) == 2);
    assert(nmf::CellIndexForColumn("a | b", 1) == 0);
    assert(nmf::CellIndexForColumn("a | b", 4) == 1);

    assert(nmf::Utf8CodepointCount(u8"héllo") == 5);
    assert(nmf::IsTableLine("| a |"));
    assert(nmf::IsTableLine("a | b"));
    assert(!nmf::IsTableLine("a \\| b"));
    assert(!nmf::IsTableLine("plain"));
}

void TestInlineFormattingHelpers() {
    assert(nmf::ShouldUnwrapMarker("text **", "** more", "**"));
    assert(!nmf::ShouldUnwrapMarker("text *", "* more", "**"));
    assert(nmf::ShouldUnwrapMarker("*", "*", "*"));
    // The inner edge of a bold span is not italic markers.
    assert(!nmf::ShouldUnwrapMarker("**", "**", "*"));
    assert(nmf::ShouldUnwrapMarker("~~", "~~", "~~"));
    assert(nmf::ShouldUnwrapMarker("`", "`", "`"));
    assert(!nmf::ShouldUnwrapMarker("", "", "**"));

    assert(nmf::ChangeHeadingLevel("Title", 1) == "# Title");
    assert(nmf::ChangeHeadingLevel("# Title", 1) == "## Title");
    assert(nmf::ChangeHeadingLevel("###### Title", 1) == "###### Title");
    assert(nmf::ChangeHeadingLevel("# Title", -1) == "Title");
    assert(nmf::ChangeHeadingLevel("Title", -1) == "Title");
    assert(nmf::ChangeHeadingLevel("  ## Indented", 1) == "  ### Indented");
    assert(nmf::ChangeHeadingLevel("#nothash", 1) == "# #nothash");

    const auto quoted = nmf::ToggleBlockquoteLines({"one", "", "two"});
    assert(quoted[0] == "> one");
    assert(quoted[1] == ">");
    assert(quoted[2] == "> two");
    const auto unquoted = nmf::ToggleBlockquoteLines(quoted);
    assert(unquoted[0] == "one");
    assert(unquoted[1] == "");
    assert(unquoted[2] == "two");
    const auto nested = nmf::ToggleBlockquoteLines({"> deep"});
    assert(nested[0] == "deep");
}

void TestLinkParsing() {
    const std::string line = "See [docs](./docs/notes.md#setup \"Title\") and <https://a.example> or https://b.example/x. End";

    const auto links = nmf::LinksOnLine(line);
    assert(links.size() == 3);
    assert(links[0].text == "docs");
    assert(links[0].target == "./docs/notes.md#setup");
    assert(links[1].target == "https://a.example");
    assert(links[2].target == "https://b.example/x");  // trailing period trimmed

    const auto atText = nmf::LinkAtPosition(line, 6);
    assert(atText && atText->text == "docs");
    assert(!nmf::LinkAtPosition("plain words", 3));

    const auto image = nmf::LinksOnLine("![alt](img/pic.png)");
    assert(image.size() == 1 && image[0].isImage && image[0].target == "img/pic.png");

    const auto reference = nmf::LinksOnLine("Use [guide][setup] here");
    assert(reference.size() == 1 && reference[0].reference == "setup");
    const auto collapsed = nmf::LinksOnLine("Use [setup][] here");
    assert(collapsed.size() == 1 && collapsed[0].reference == "setup");

    const std::vector<std::string> doc{"text", "[setup]: https://example.com/setup", "more"};
    const auto resolved = nmf::ResolveReference(doc, "SETUP");
    assert(resolved && *resolved == "https://example.com/setup");
    assert(!nmf::ResolveReference(doc, "missing"));

    const auto parens = nmf::LinksOnLine("[wiki](https://x.example/A_(b))");
    assert(parens.size() == 1 && parens[0].target == "https://x.example/A_(b)");
}

void TestLinkClassification() {
    assert(nmf::ClassifyLinkTarget("https://example.com") == nmf::LinkKind::External);
    assert(nmf::ClassifyLinkTarget("mailto:x@example.com") == nmf::LinkKind::External);
    assert(nmf::ClassifyLinkTarget("#section-one") == nmf::LinkKind::Anchor);
    assert(nmf::ClassifyLinkTarget("docs/readme.md") == nmf::LinkKind::LocalFile);
    assert(nmf::ClassifyLinkTarget("..\\up.md") == nmf::LinkKind::LocalFile);

    const auto split = nmf::SplitLocalTarget("my%20file.md#the-part");
    assert(split.path == "my file.md");
    assert(split.fragment == "the-part");

    assert(nmf::GithubSlug("Hello World!") == "hello-world");
    assert(nmf::GithubSlug("Setup & Config") == "setup--config");
    assert(nmf::GithubSlug("under_score") == "under_score");
}

void TestHtmlExport() {
    assert(nmf::RemoveSourcepos("<p data-sourcepos=\"1:1-2:3\">x</p>") == "<p>x</p>");
    assert(nmf::RemoveSourcepos("<h1 id=\"a\" data-sourcepos=\"1:1-1:5\">T</h1><p data-sourcepos=\"3:1-3:2\">b</p>")
           == "<h1 id=\"a\">T</h1><p>b</p>");
    assert(nmf::RemoveSourcepos("<p>no attrs</p>") == "<p>no attrs</p>");

    const std::string fragment = "<h1>Title</h1><p>Body &amp; more</p>";
    const auto payload = nmf::BuildClipboardHtml(fragment);
    // Offsets in the header must point exactly at the fragment.
    const auto readOffset = [&](const char* key) {
        const auto position = payload.find(key);
        assert(position != std::string::npos);
        return static_cast<size_t>(std::stoul(payload.substr(position + strlen(key), 10)));
    };
    const auto startFragment = readOffset("StartFragment:");
    const auto endFragment = readOffset("EndFragment:");
    const auto endHtml = readOffset("EndHTML:");
    assert(payload.substr(startFragment, endFragment - startFragment) == fragment);
    assert(endHtml == payload.size());
    assert(payload.find("<!--StartFragment-->") + strlen("<!--StartFragment-->") == startFragment);
}

void TestTocGeneration() {
    const std::vector<std::string> doc{
        "# Title",
        "",
        "## Alpha",
        "",
        "### Sub",
        "",
        "## Alpha",
        "",
    };
    const auto toc = nmf::BuildTocLines(doc);
    assert(toc.size() == 3);
    assert(toc[0] == "- [Alpha](#alpha)");
    assert(toc[1] == "  - [Sub](#sub)");
    assert(toc[2] == "- [Alpha](#alpha-1)");  // GitHub duplicate suffix

    bool changed = false;
    const auto inserted = nmf::UpdateToc(doc, 2, changed);
    assert(changed);
    assert(inserted[2] == nmf::kTocStartMarker);
    assert(inserted[3] == "- [Alpha](#alpha)");
    assert(inserted[6] == nmf::kTocEndMarker);

    // Second update on the result is idempotent.
    bool changedAgain = true;
    const auto updated = nmf::UpdateToc(inserted, 0, changedAgain);
    assert(!changedAgain);
    assert(updated == inserted);
}

void TestDocumentCleanup() {
    const std::vector<std::string> input{
        "# Title   ",
        "line with break  ",
        "* star item",
        "+ plus item",
        "  * nested star",
        "",
        "",
        "",
        "## Next",
        "text",
        "```",
        "code   * keep",
        "```",
        "| a | b |",
        "| - | - |",
        "| 1 | 2 |",
        "",
        "",
    };
    const auto cleaned = nmf::CleanupDocumentLines(input, nmf::CleanupOptions{});

    assert(cleaned[0] == "# Title");                    // trailing ws gone
    // hard break (two spaces) preserved
    bool foundBreak = false;
    bool foundStar = false;
    for (const auto& line : cleaned) {
        if (line == "line with break  ") {
            foundBreak = true;
        }
        if (line == "code   * keep") {
            foundStar = true;  // fenced content untouched
        }
        assert(line != "* star item");
        assert(line != "+ plus item");
    }
    assert(foundBreak);
    assert(foundStar);

    // bullets normalized
    assert(std::find(cleaned.begin(), cleaned.end(), "- star item") != cleaned.end());
    assert(std::find(cleaned.begin(), cleaned.end(), "- plus item") != cleaned.end());
    assert(std::find(cleaned.begin(), cleaned.end(), "  - nested star") != cleaned.end());

    // triple blank collapsed to one, blank inserted around headings
    for (size_t index = 1; index < cleaned.size(); ++index) {
        assert(!(cleaned[index].empty() && cleaned[index - 1].empty()));
    }
    const auto next = std::find(cleaned.begin(), cleaned.end(), "## Next");
    assert(next != cleaned.end());
    assert((next - 1)->empty());
    assert((next + 1)->empty());

    // table formatted
    assert(std::find(cleaned.begin(), cleaned.end(), "| a   | b   |") != cleaned.end());

    // no trailing blank lines
    assert(!cleaned.empty() && !cleaned.back().empty());
}

void TestDocumentStats() {
    const std::vector<std::string> lines{
        "---",
        "title: Ignored Words Here",
        "---",
        "",
        "# Heading",
        "",
        "One two three.",
        "",
        "```",
        "code words ignored",
        "```",
        "",
        "Vier fünf.",
    };
    const auto frontmatter = nmf::DetectFrontmatter(lines);
    assert(frontmatter.present && frontmatter.endLine == 2);

    const auto stats = nmf::ComputeStats(lines);
    // Heading + "One two three." + "Vier fünf." = 1 + 3 + 2 = 6 words.
    assert(stats.words == 6);
    assert(stats.readingMinutes == 1);
    assert(stats.characters > 0);

    assert(!nmf::DetectFrontmatter({"# No front matter"}).present);
    assert(!nmf::DetectFrontmatter({"---", "never closed"}).present);

    const auto splitCrlf = nmf::SplitLines("a\r\nb\nc\rd");
    assert(splitCrlf.size() == 4);
    assert(splitCrlf[0] == "a" && splitCrlf[1] == "b" && splitCrlf[2] == "c" && splitCrlf[3] == "d");
}

void TestBreadcrumb() {
    const auto outline = nmf::MarkdownOutline::Parse("# One\n\ntext\n\n## Two\n\nmore\n\n### Three\n\nend\n\n## Late\n");
    const auto atThree = nmf::BreadcrumbChain(outline.Headings(), 9);
    assert(atThree.size() == 3);
    assert(atThree[0] == "One" && atThree[1] == "Two" && atThree[2] == "Three");
    const auto atLate = nmf::BreadcrumbChain(outline.Headings(), 12);
    assert(atLate.size() == 2);
    assert(atLate[1] == "Late");
    const auto atTop = nmf::BreadcrumbChain(outline.Headings(), 0);
    assert(atTop.size() == 1 && atTop[0] == "One");
}

void TestFrontmatterRendering() {
    nmf::MarkdownRenderer renderer;
    const auto rendered = renderer.Render("---\ntitle: Hi\ntags: [a, b]\n---\n\n# Real Heading\n", L"");
    assert(rendered.bodyHtml.find("nmf-frontmatter") != std::string::npos);
    assert(rendered.bodyHtml.find("title: Hi") != std::string::npos);
    // Heading keeps its original (blanked-line-preserving) source line: line 6 -> sourcepos 6.
    assert(rendered.bodyHtml.find("<h1 id=\"nmf-heading-real-heading\" data-sourcepos=\"6:1-") != std::string::npos);
    // No stray <hr> from the --- delimiters.
    assert(rendered.bodyHtml.find("<hr") == std::string::npos);
}

void TestRendererThemes() {
    nmf::MarkdownRenderer renderer;
    const std::string markdown = "# T\n\n```cpp\nint x;\n```\n";

    const auto autoTheme = renderer.Render(markdown, L"");
    assert(autoTheme.documentHtml.find("color-scheme: light dark") != std::string::npos);
    assert(autoTheme.documentHtml.find("@media (prefers-color-scheme: dark)") != std::string::npos);
    assert(autoTheme.documentHtml.find(".hljs-keyword") != std::string::npos);

    renderer.SetTheme("dark");
    const auto dark = renderer.Render(markdown, L"");
    assert(dark.documentHtml.find("color-scheme: dark") != std::string::npos);
    assert(dark.documentHtml.find("@media (prefers-color-scheme: dark)") == std::string::npos);
    assert(dark.documentHtml.find("background: #1f1f1f") != std::string::npos);

    renderer.SetTheme("light");
    const auto light = renderer.Render(markdown, L"");
    assert(light.documentHtml.find("color-scheme: light") != std::string::npos);
    assert(light.documentHtml.find("#1f1f1f") == std::string::npos);

    renderer.SetTheme("bogus");  // falls back to auto
    const auto fallback = renderer.Render(markdown, L"");
    assert(fallback.documentHtml.find("color-scheme: light dark") != std::string::npos);

    renderer.SetCustomCss("body { letter-spacing: 1px; }");
    const auto custom = renderer.Render(markdown, L"");
    assert(custom.documentHtml.find("/* user custom css */") != std::string::npos);
    assert(custom.documentHtml.find("letter-spacing: 1px") != std::string::npos);
}

void TestWebViewUserDataFolder() {
    const auto folder = nmf::DefaultWebViewUserDataFolder().wstring();
    assert(folder.find(L"NppMarkdownFeatures") != std::wstring::npos);
    assert(folder.find(L"WebView2") != std::wstring::npos);
    assert(folder.find(L"Program Files") == std::wstring::npos);
}

}  // namespace

int main() {
    TestExtensionDetection();
    TestSettingsDefaultsAndRoundTrip();
    TestMarkdownRender();
    TestMarkdownRenderSourcepos();
    TestMarkdownRenderTaskListAndFootnotes();
    TestMarkdownRenderMermaid();
    TestMarkdownOutline();
    TestMarkdownOutlineSetextAndInline();
    TestHtmlEscape();
    TestBlockScrollSync();
    TestFeatureToggle();
    TestListItemParsing();
    TestListContinuation();
    TestToggleTaskCheckbox();
    TestRenumberListBlock();
    TestTableParsingAndFormatting();
    TestTableColumnOps();
    TestTableCellGeometry();
    TestInlineFormattingHelpers();
    TestLinkParsing();
    TestLinkClassification();
    TestHtmlExport();
    TestTocGeneration();
    TestDocumentCleanup();
    TestDocumentStats();
    TestBreadcrumb();
    TestFrontmatterRendering();
    TestRendererThemes();
    TestWebViewUserDataFolder();
    std::cout << "nmf_tests passed\n";
    return 0;
}

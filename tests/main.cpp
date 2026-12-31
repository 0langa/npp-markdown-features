#include "core/DocumentStats.h"
#include "core/HtmlExport.h"
#include "core/InlineFormatting.h"
#include "core/LinkTools.h"
#include "core/ListEditing.h"
#include "core/LineDiff.h"
#include "core/MarkdownDocument.h"
#include "core/MarkdownViewFeature.h"
#include "core/PreviewUrl.h"
#include "core/Slug.h"
#include "core/TableEditing.h"
#include "core/TocGenerator.h"
#include "core/ScrollSync.h"
#include "core/SettingsStore.h"
#include "core/Strings.h"
#include "plugin/PreviewCommands.h"
#include "rendering/MarkdownRenderer.h"
#include "rendering/WebViewUserDataFolder.h"
#include "ui/SettingsPage.h"
#include "ui/kit/Canvas.h"
#include "ui/kit/Ui.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>

namespace {

int g_failures = 0;

void ReportFailure(const char* expression, int line) {
    std::cerr << "tests/main.cpp:" << line << ": failed: " << expression << "\n";
    ++g_failures;
}

// Unlike assert, this also checks in Release builds, which is what CI runs.
#define CHECK(expression) ((expression) ? (void)0 : ReportFailure(#expression, __LINE__))

using nmf::preview::BelongsToPage;
using nmf::preview::EditsSource;
using nmf::preview::NeedsSource;
static_assert(NeedsSource(43001) && NeedsSource(43002) && NeedsSource(43003) && NeedsSource(43010));
static_assert(NeedsSource(43011) && NeedsSource(43054) && NeedsSource(43004) && NeedsSource(43044));
static_assert(!NeedsSource(43005) && !NeedsSource(43045));  // Marking a line does not move there.
static_assert(!NeedsSource(43013));  // Find in Files does not select editor text.
static_assert(!NeedsSource(41003) && !EditsSource(41003));  // Close must preserve the preview on Cancel.
static_assert(EditsSource(42001) && EditsSource(42003) && EditsSource(42005) && EditsSource(42010));
static_assert(!EditsSource(42002) && !EditsSource(42007) && !EditsSource(42029));  // copying is not editing
static_assert(!BelongsToPage('W', true, false, false) && !BelongsToPage('F', true, false, false) && !BelongsToPage('S', true, false, false));
static_assert(!BelongsToPage(VK_TAB, true, false, false) && !BelongsToPage(VK_F3, false, false, false) && !BelongsToPage(VK_LEFT, false, false, true));
static_assert(!BelongsToPage('V', true, false, false));  // Notepad++ explains that the preview is read-only.
static_assert(BelongsToPage('C', true, false, false) && BelongsToPage(VK_NEXT, false, false, false) && BelongsToPage(VK_OEM_PLUS, true, false, false));
static_assert(!BelongsToPage(VK_NEXT, true, false, false));  // Ctrl+PageDown switches tabs.

void TestExtensionDetection() {
    const std::vector<std::wstring> extensions{L".md", L".markdown"};
    CHECK(nmf::EndsWithMarkdownExtension(L"C:\\tmp\\README.md", extensions));
    CHECK(nmf::EndsWithMarkdownExtension(L"C:\\tmp\\README.MD", extensions));
    CHECK(nmf::EndsWithMarkdownExtension(L"C:\\tmp\\notes.markdown", extensions));
    CHECK(!nmf::EndsWithMarkdownExtension(L"C:\\tmp\\notes.txt", extensions));
}

void TestSettingsDefaultsAndRoundTrip() {
    const auto path = std::filesystem::temp_directory_path() / L"nmf-settings-test.json";
    std::error_code ec;
    std::filesystem::remove(path, ec);

    nmf::SettingsStore store(path);
    auto settings = store.Load();
    CHECK(settings.schemaVersion == 1);
    CHECK(settings.markdownView.startupMode == nmf::StartupMode::LastUsed);
    CHECK(settings.markdownView.lastMode == nmf::DisplayMode::Raw);
    CHECK(settings.statusBar.stats);
    CHECK(settings.markdownView.extensions.size() == 2);

    settings.markdownView.startupMode = nmf::StartupMode::Raw;
    settings.markdownView.lastMode = nmf::DisplayMode::Rendered;
    settings.statusBar.stats = false;
    settings.markdownView.extensions = {L".md", L".mdown"};
    settings.markdownView.theme = L"dark";
    settings.markdownView.customCssPath = L"C:\\styles\\my.css";
    settings.markdownView.zoom = 1.5;
    settings.markdownView.toggleScope = L"perFile";
    settings.markdownView.refreshMode = L"onType";
    settings.outline.visible = true;
    settings.listEditing.smartEnter = false;
    settings.tableEditing.smartTab = false;
    settings.linkTools.pasteUrlAsLink = false;
    store.Save(settings);

    auto loaded = store.Load();
    CHECK(loaded.markdownView.startupMode == nmf::StartupMode::Raw);
    CHECK(loaded.markdownView.lastMode == nmf::DisplayMode::Rendered);
    CHECK(!loaded.statusBar.stats);
    CHECK(loaded.markdownView.extensions.size() == 2);
    CHECK(loaded.markdownView.extensions[1] == L".mdown");
    CHECK(loaded.markdownView.theme == L"dark");
    CHECK(loaded.markdownView.customCssPath == L"C:\\styles\\my.css");
    CHECK(loaded.markdownView.zoom == 1.5);
    CHECK(loaded.markdownView.toggleScope == L"perFile");
    CHECK(loaded.markdownView.refreshMode == L"onType");
    CHECK(loaded.outline.visible);
    CHECK(!loaded.listEditing.smartEnter);
    CHECK(!loaded.tableEditing.smartTab);
    CHECK(!loaded.linkTools.pasteUrlAsLink);

    // Settings written by 1.0.2 keep reopening files the way they were left.
    std::ofstream(path) << R"({"markdownView": {"defaultMode": "rendered"}})";
    const auto migrated = store.Load();
    CHECK(migrated.markdownView.startupMode == nmf::StartupMode::LastUsed);
    CHECK(migrated.markdownView.lastMode == nmf::DisplayMode::Rendered);
    std::filesystem::remove(path, ec);
}

void TestTextDecoding() {
    CHECK(nmf::DecodeTextFile("\xEF\xBB\xBF" "a") == "a");
    CHECK(nmf::DecodeTextFile(u8"grün") == u8"grün");
    CHECK(nmf::DecodeTextFile(std::string("\xFF\xFE" "a\0\xFC\0", 6)) == u8"aü");
    CHECK(nmf::DecodeTextFile(std::string("\xFE\xFF" "\0a", 4)) == "a");
    CHECK(!nmf::DecodeTextFile("gr\xFCn").empty());  // not UTF-8: must not throw
    CHECK(nmf::Utf8ToWideLossy("f\xFC").size() == 2);
}

void TestMarkdownRender() {
    nmf::MarkdownRenderer renderer;
    const auto rendered = renderer.Render("# Title\n\n- one\n- two\n\n| A | B |\n| - | - |\n| 1 | 2 |\n\n```cpp\nint x = 1;\n```\n");
    CHECK(rendered.bodyHtml.find("<h1 id=\"title\" data-sourcepos=\"1:1-") != std::string::npos);
    CHECK(rendered.bodyHtml.find("one</li>") != std::string::npos);
    CHECK(rendered.bodyHtml.find("<table") != std::string::npos);
    CHECK(rendered.bodyHtml.find("language-cpp") != std::string::npos);
    CHECK(rendered.bodyHtml.find("<p data-sourcepos=") == std::string::npos);  // no loose paragraphs in this input
    CHECK(rendered.documentHtml.find("<base") == std::string::npos);  // would leak the local path and break #anchors
}

void TestMarkdownRenderSourcepos() {
    nmf::MarkdownRenderer renderer;
    const auto rendered = renderer.Render("# One\n\nParagraph here.\n\n> quote\n");
    CHECK(rendered.bodyHtml.find("data-sourcepos=\"1:1-") != std::string::npos);
    CHECK(rendered.bodyHtml.find("<p data-sourcepos=\"3:1-") != std::string::npos);
    CHECK(rendered.bodyHtml.find("<blockquote data-sourcepos=\"5:1-") != std::string::npos);
}

void TestMarkdownRenderTaskListAndFootnotes() {
    nmf::MarkdownRenderer renderer;
    const auto tasks = renderer.Render("- [x] done\n- [ ] todo\n");
    CHECK(tasks.bodyHtml.find("type=\"checkbox\"") != std::string::npos);
    CHECK(tasks.bodyHtml.find("checked") != std::string::npos);

    const auto notes = renderer.Render("Hi[^1]\n\n[^1]: A note\n");
    CHECK(notes.bodyHtml.find("footnote") != std::string::npos);
}

void TestMarkdownRenderMermaid() {
    nmf::MarkdownRenderer renderer;
    const auto rendered = renderer.Render("```mermaid\nflowchart TD\n  A --> B\n```\n");
    CHECK(rendered.bodyHtml.find("class=\"language-mermaid\"") != std::string::npos);
    CHECK(rendered.bodyHtml.find("flowchart TD") != std::string::npos);
    CHECK(rendered.bodyHtml.find("A --&gt; B") != std::string::npos);
}

void TestMarkdownOutline() {
    const auto outline = nmf::MarkdownOutline::Parse("# One\n\nText\n\n## Two\n\n```md\n# Ignored\n```\n\n# One\n");
    CHECK(outline.Headings().size() == 3);
    CHECK(outline.Headings()[0].anchorId == "one");
    CHECK(outline.Headings()[1].anchorId == "two");
    CHECK(outline.Headings()[2].anchorId == "one-1");
    CHECK(outline.HeadingByAnchor("two") && outline.HeadingByAnchor("two")->line == 4);
    CHECK(!outline.HeadingByAnchor("three"));

    // YAML front matter is not a heading, and lines keep their numbers.
    const auto yaml = nmf::MarkdownOutline::Parse("---\ntitle: My doc\nauthor: me\n---\n\n# Real\n");
    CHECK(yaml.Headings().size() == 1);
    CHECK(yaml.Headings()[0].text == "Real" && yaml.Headings()[0].line == 5);
}

void TestSlugs() {
    CHECK(nmf::GithubSlug("Hello World!") == "hello-world");
    CHECK(nmf::GithubSlug("Setup & Config") == "setup--config");
    CHECK(nmf::GithubSlug("under_score") == "under_score");
    CHECK(nmf::GithubSlug(u8"Über uns") == u8"über-uns");
    CHECK(nmf::GithubSlug(u8"Привет, мир") == u8"привет-мир");
    CHECK(nmf::GithubSlug(u8"你好 世界") == u8"你好-世界");
    CHECK(nmf::GithubSlug(u8"🚀 Launch") == "-launch");
    CHECK(nmf::GithubSlug(u8"𠮷野家") == u8"𠮷野家");  // letters outside the BMP stay
    CHECK(nmf::GithubSlug(u8"İletişim") == u8"i̇letişim");
    CHECK(nmf::GithubSlug(u8"తెలుగు పాఠం") == u8"తెలుగు-పాఠం");
    CHECK(nmf::GithubSlug(u8"E = mc²") == "e--mc");

    nmf::SlugCounter counter;
    CHECK(counter.Next("Foo") == "foo");
    CHECK(counter.Next("Foo") == "foo-1");
    CHECK(counter.Next("Foo 1") == "foo-1-1");
    CHECK(counter.Next("!!!") == "section");
}

void TestMarkdownOutlineSetextAndInline() {
    const auto outline = nmf::MarkdownOutline::Parse("Setext Title\n============\n\nBody\n\nSecond\n------\n\n### Code `x` and *emph*\n");
    CHECK(outline.Headings().size() == 3);
    CHECK(outline.Headings()[0].level == 1);
    CHECK(outline.Headings()[0].line == 0);
    CHECK(outline.Headings()[0].text == "Setext Title");
    CHECK(outline.Headings()[1].level == 2);
    CHECK(outline.Headings()[1].line == 5);
    CHECK(outline.Headings()[2].text == "Code x and emph");
    CHECK(outline.Headings()[2].line == 8);
}

void TestHtmlEscape() {
    CHECK(nmf::EscapeHtmlText("<tag attr=\"&\">'") == "&lt;tag attr=&quot;&amp;&quot;&gt;&#39;");
}

void TestScrollTargets() {
    const auto target = nmf::TargetForEditorLine(5, 0.4);
    CHECK(target.sourceLine == 6.0);
    CHECK(target.ratio == 0.4);
    CHECK(nmf::EditorLineForTarget(target) == 5);
    CHECK(nmf::EditorLineForTarget({0.9, 12.7}) == 11);
    CHECK(nmf::EditorLineForTarget({0.9, -1.0}) == -1);
}

void TestFeatureToggle() {
    int hidden = 0;
    int shown = 0;
    int editorLine = 0;
    std::string html;
    std::string text = "# Hello";
    nmf::ScrollTarget shownAt{};
    nmf::MarkdownViewFeature feature(
        [&](const nmf::ActiveDocument&) { return text; },
        [](const nmf::ActiveDocument&) { return 0.4; },
        [](const nmf::ActiveDocument&) { return nmf::ScrollTarget{0.55, 3.0}; },
        [&](const nmf::ActiveDocument&) { return editorLine; },
        [&](HWND, const std::string& rendered, const std::wstring&, const nmf::ScrollTarget& scrollTarget) {
            ++shown;
            html = rendered;
            shownAt = scrollTarget;
        },
        [&]() {
            ++hidden;
            return nmf::ScrollTarget{0.6, 7.25};
        },
        [&](const nmf::ActiveDocument&, const nmf::ScrollTarget& target) { editorLine = nmf::EditorLineForTarget(target); },
        [](const std::wstring&) {});

    nmf::AppSettings settings;
    feature.LoadSettings(settings);
    CHECK(!feature.IsRenderedMode());
    const nmf::ActiveDocument markdown{reinterpret_cast<HWND>(1), L"C:\\tmp\\a.md"};
    const nmf::ActiveDocument other{reinterpret_cast<HWND>(1), L"C:\\tmp\\a.txt"};

    feature.OnDocumentChanged(markdown);
    CHECK(hidden == 1 && shown == 0);

    feature.OnCommand(nmf::PluginCommand::ToggleRenderedView, markdown);
    CHECK(feature.IsRenderedMode());
    CHECK(shown == 1);
    CHECK(html.find("Hello</h1>") != std::string::npos);
    CHECK(shownAt.sourceLine == 1.0);

    // Re-activating the same unchanged document must not re-render.
    feature.OnDocumentChanged(markdown);
    CHECK(shown == 1);

    // Saving re-renders the same document but keeps the rendered position.
    feature.OnFileSaved(markdown);
    CHECK(shown == 2);
    CHECK(shownAt.sourceLine == 3.0);

    // Closing hands the position to the editor, and reopening without moving
    // continues at the exact same place.
    feature.OnCommand(nmf::PluginCommand::ToggleRenderedView, markdown);
    CHECK(!feature.IsRenderedMode() && editorLine == 6);
    feature.OnCommand(nmf::PluginCommand::ToggleRenderedView, markdown);
    CHECK(shownAt.sourceLine == 7.25);
    feature.OnCommand(nmf::PluginCommand::ToggleRenderedView, markdown);
    editorLine = 20;
    feature.OnCommand(nmf::PluginCommand::ToggleRenderedView, markdown);
    CHECK(shownAt.sourceLine == 21.0);

    // New settings restyle the open preview without closing it.
    auto view = feature.Settings();
    view.theme = L"dark";
    feature.UpdateSettings(view);
    CHECK(feature.IsRenderedMode());

    const int before = hidden;
    feature.OnDocumentChanged(other);
    CHECK(hidden == before + 1);
    CHECK(feature.IsRenderedMode());  // the next Markdown tab opens rendered

    feature.OnPreviewUnavailable();
    CHECK(!feature.IsRenderedMode());

    feature.OnCommand(nmf::PluginCommand::ToggleRenderedView, markdown);
    feature.SaveSettings(settings);
    CHECK(settings.markdownView.lastMode == nmf::DisplayMode::Rendered);
    CHECK(settings.markdownView.startupMode == nmf::StartupMode::LastUsed);
    settings.markdownView.startupMode = nmf::StartupMode::Raw;
    feature.LoadSettings(settings);
    CHECK(!feature.IsRenderedMode());
}

void TestListItemParsing() {
    auto bullet = nmf::ParseListItem("  - item text");
    CHECK(bullet && !bullet->isOrdered && !bullet->isTask && !bullet->isQuote);
    CHECK(bullet->indent == "  ");
    CHECK(bullet->bulletChar == '-');
    CHECK(bullet->content == "item text");

    auto ordered = nmf::ParseListItem("12) content");
    CHECK(ordered && ordered->isOrdered);
    CHECK(ordered->orderedNumber == 12);
    CHECK(ordered->orderedDelimiter == ')');

    auto task = nmf::ParseListItem("* [x] done");
    CHECK(task && task->isTask && task->taskChecked);
    CHECK(task->bulletChar == '*');
    CHECK(task->content == "done");

    auto quote = nmf::ParseListItem("> quoted");
    CHECK(quote && quote->isQuote);
    CHECK(quote->quotePrefix == "> ");
    CHECK(quote->content == "quoted");

    auto nestedQuote = nmf::ParseListItem("> > deep");
    CHECK(nestedQuote && nestedQuote->quotePrefix == "> > ");

    CHECK(!nmf::ParseListItem("plain text"));
    CHECK(!nmf::ParseListItem("-not a list"));
    CHECK(!nmf::ParseListItem("1.also not"));
    CHECK(!nmf::ParseListItem(""));
    // "[x]" without trailing space boundary is content, not a task box.
    auto notTask = nmf::ParseListItem("- [x]y");
    CHECK(notTask && !notTask->isTask);
}

void TestListContinuation() {
    auto bullet = nmf::ContinuationForLine("- item");
    CHECK(bullet && !bullet->terminate && bullet->prefix == "- ");

    auto nested = nmf::ContinuationForLine("    * sub");
    CHECK(nested && nested->prefix == "    * ");

    auto ordered = nmf::ContinuationForLine("3. step");
    CHECK(ordered && ordered->prefix == "4. ");

    auto padded = nmf::ContinuationForLine("09. step");
    CHECK(padded && padded->prefix == "10. ");
    auto padded2 = nmf::ContinuationForLine("01. step");
    CHECK(padded2 && padded2->prefix == "02. ");

    auto paren = nmf::ContinuationForLine("1) step");
    CHECK(paren && paren->prefix == "2) ");

    auto task = nmf::ContinuationForLine("- [x] done");
    CHECK(task && task->prefix == "- [ ] ");

    auto quote = nmf::ContinuationForLine("> words");
    CHECK(quote && quote->prefix == "> ");

    auto emptyItem = nmf::ContinuationForLine("- ");
    CHECK(emptyItem && emptyItem->terminate);
    auto emptyTask = nmf::ContinuationForLine("- [ ] ");
    CHECK(emptyTask && emptyTask->terminate);
    auto emptyQuote = nmf::ContinuationForLine("> ");
    CHECK(emptyQuote && emptyQuote->terminate);

    CHECK(!nmf::ContinuationForLine("plain paragraph"));
    CHECK(!nmf::ContinuationForLine(""));
}

void TestToggleTaskCheckbox() {
    CHECK(nmf::ToggleTaskCheckbox("- [ ] todo") == "- [x] todo");
    CHECK(nmf::ToggleTaskCheckbox("- [x] done") == "- [ ] done");
    CHECK(nmf::ToggleTaskCheckbox("- [X] DONE") == "- [ ] DONE");
    CHECK(nmf::ToggleTaskCheckbox("  1. [ ] ordered") == "  1. [x] ordered");
    CHECK(nmf::ToggleTaskCheckbox("- plain item") == "- [ ] plain item");
    CHECK(nmf::ToggleTaskCheckbox("  plain text") == "  - [ ] plain text");
    CHECK(nmf::ToggleTaskCheckbox("") == "- [ ] ");
}

using Lines = std::vector<std::string>;

Lines Renumber(const Lines& lines, int line = 0) {
    return nmf::RenumberListAt(lines, line, nmf::RepeatedNumbers::Count);
}

void TestRenumberList() {
    CHECK(Renumber({"1. one", "5. two", "2. three", "   1. nested a", "   7. nested b", "9. four"})
          == Lines({"1. one", "2. two", "3. three", "   1. nested a", "   2. nested b", "4. four"}));

    // Starting number is preserved; padding respected.
    CHECK(Renumber({"4. a", "9. b"}) == Lines({"4. a", "5. b"}));
    CHECK(Renumber({"01. a", "07. b"}) == Lines({"01. a", "02. b"}));

    // Mixed content and tasks survive, blank lines between items too.
    CHECK(Renumber({"1. [x] done", "4. [ ] todo", "- bullet", "3. restart"}) == Lines({"1. [x] done", "2. [ ] todo", "- bullet", "3. restart"}));
    CHECK(Renumber({"1. a", "", "5. b", "", "text"}) == Lines({"1. a", "", "2. b", "", "text"}));

    // From 9 to 10 the marker grows, so nested content has to move along.
    const Lines grown{"8. a", "8. b", "   - child", "8. c", "   - child", "", "   text"};
    CHECK(Renumber(grown) == Lines({"8. a", "9. b", "   - child", "10. c", "    - child", "", "    text"}));
    CHECK(Renumber({"10. a", "100. b", "     - child"}) == Lines({"10. a", "11. b", "    - child"}));
    // Tabs stay tabs for as long as they reach the content.
    CHECK(Renumber({"9. a", "9. b", "\t- child"}) == Lines({"9. a", "10. b", "\t- child"}));
    CHECK(Renumber({"99. a", "99. b", "\t- child"}) == Lines({"99. a", "100. b", "     - child"}));

    // Lists that repeat a number on purpose are only counted when asked to.
    const auto typed = [](const Lines& lines, int line) { return nmf::RenumberListAt(lines, line, nmf::RepeatedNumbers::Keep); };
    CHECK(typed({"1. a", "2. new", "1. b", "1. c"}, 1) == Lines({"1. a", "1. new", "1. b", "1. c"}));
    CHECK(typed({"1. a", "2. new", "2. b", "3. c"}, 1) == Lines({"1. a", "2. new", "3. b", "4. c"}));
    CHECK(typed({"1. a", "2. "}, 1) == Lines({"1. a", "2. "}));
    CHECK(Renumber({"1. a", "1. b"}) == Lines({"1. a", "2. b"}));

    // Text elsewhere and numbers in code stay as they are.
    CHECK(Renumber({"```", "1. a", "1. b", "```"}, 1) == Lines({"```", "1. a", "1. b", "```"}));
    CHECK(Renumber({"text", "", "1. a", "1. b"}, 0) == Lines({"text", "", "1. a", "1. b"}));
}

void TestThematicBreaksAreNotLists() {
    CHECK(!nmf::ParseListItem("* * *"));
    CHECK(!nmf::ParseListItem("- - -"));
    CHECK(!nmf::ContinuationForLine("* * *"));
    CHECK(nmf::ToggleTaskCheckbox("-") == "- [ ] ");
}

void TestBlockMap() {
    const nmf::MarkdownDocument document(Lines{
        "---", "title: x", "---", "",
        "text", "````md", "```", "| a | b |", "```", "````", "",
        "    indented", "", "after",
        "", "- item", "  ```", "  code", "  ```", "",
        "<pre>", "", "* x", "</pre>", "",
        "intro", "| a | b |", "| - | - |", "| 1 | 2 |", "",
        "> | q | r |", "> | - | - |", "",
        "- | c | d |", "  | - | - |",
    });
    const nmf::BlockMap blocks(document);
    CHECK(document.Frontmatter().present && document.Frontmatter().endLine == 2);
    CHECK(blocks.IsVerbatim(1) && !blocks.IsCode(1) && !blocks.IsVerbatim(4));
    CHECK(blocks.IsCode(5) && blocks.IsCode(7) && blocks.IsCode(9) && !blocks.IsCode(10));
    CHECK(blocks.IsCode(11) && !blocks.IsCode(12) && !blocks.IsCode(13));
    CHECK(blocks.IsCode(17) && !blocks.IsCode(15));
    CHECK(blocks.IsVerbatim(20) && blocks.IsVerbatim(22) && blocks.IsVerbatim(23) && !blocks.IsVerbatim(24));
    CHECK(!blocks.IsTable(25) && blocks.IsTable(26) && blocks.IsTable(28));
    CHECK(blocks.IsTable(33));  // a table, but its first row belongs to a list item
    CHECK(blocks.Tables().size() == 1 && blocks.Tables()[0].first == 26 && blocks.Tables()[0].last == 28);
    CHECK(blocks.TopLevelFences().size() == 1);
}

void TestTableParsingAndFormatting() {
    const std::vector<std::string> lines{
        "| Name | Value |",
        "| :-- | --: |",
        "| a | 1 |",
        "| longer cell | 22 |",
    };
    const auto table = nmf::ParseTable(lines);
    CHECK(table);
    CHECK(table->header.size() == 2);
    CHECK(table->header[0] == "Name");
    CHECK(table->alignments[0] == nmf::TableAlignment::Left);
    CHECK(table->alignments[1] == nmf::TableAlignment::Right);
    CHECK(table->rows.size() == 2);
    CHECK(table->rows[1][0] == "longer cell");

    const auto formatted = nmf::FormatTable(*table);
    CHECK(formatted.size() == 4);
    CHECK(formatted[0] == "| Name        | Value |");
    CHECK(formatted[1] == "| :---------- | ----: |");
    CHECK(formatted[2] == "| a           |     1 |");
    CHECK(formatted[3] == "| longer cell |    22 |");

    // Escaped pipes stay inside a cell.
    const auto cells = nmf::SplitTableRow("| a \\| b | c |");
    CHECK(cells.size() == 2);
    CHECK(cells[0] == "a \\| b");

    // Cells beyond the header are not rendered, but they are the user's text.
    const auto surplus = nmf::ParseTable({"| a | b |", "| - | - |", "| 1 | 2 | keep |", "| x | y ||"});
    CHECK(surplus);
    CHECK(nmf::FormatTable(*surplus) == std::vector<std::string>({"| a   | b   |", "| --- | --- |", "| 1   | 2   | keep |", "| x   | y   |"}));

    // Missing outer pipes still parse.
    const auto loose = nmf::SplitTableRow("one | two");
    CHECK(loose.size() == 2 && loose[0] == "one" && loose[1] == "two");
}

void TestTableColumnOps() {
    nmf::MarkdownTable table;
    table.header = {"A", "B"};
    table.alignments = {nmf::TableAlignment::None, nmf::TableAlignment::Right};
    table.rows = {{"1", "2"}, {"3", "4"}};

    nmf::InsertTableColumn(table, 0);
    CHECK(table.header.size() == 3);
    CHECK(table.header[1].empty());
    CHECK(table.rows[0].size() == 3 && table.rows[0][2] == "2");
    CHECK(table.alignments[2] == nmf::TableAlignment::Right);

    CHECK(nmf::DeleteTableColumn(table, 1));
    CHECK(table.header.size() == 2);
    CHECK(table.rows[0][1] == "2");

    nmf::CycleTableColumnAlignment(table, 0);
    CHECK(table.alignments[0] == nmf::TableAlignment::Left);
    nmf::CycleTableColumnAlignment(table, 0);
    CHECK(table.alignments[0] == nmf::TableAlignment::Center);
    nmf::CycleTableColumnAlignment(table, 0);
    CHECK(table.alignments[0] == nmf::TableAlignment::Right);
    nmf::CycleTableColumnAlignment(table, 0);
    CHECK(table.alignments[0] == nmf::TableAlignment::None);

    nmf::MarkdownTable single;
    single.header = {"only"};
    CHECK(!nmf::DeleteTableColumn(single, 0));
}

void TestTableCellGeometry() {
    const std::string formatted = "| Name        | Value |";
    const auto ranges = nmf::FormattedCellRanges(formatted);
    CHECK(ranges.size() == 2);
    CHECK(formatted.substr(ranges[0].start, ranges[0].end - ranges[0].start) == "Name       ");
    CHECK(formatted.substr(ranges[1].start, ranges[1].end - ranges[1].start) == "Value");

    CHECK(nmf::CellIndexForColumn("| a | b | c |", 3) == 0);
    CHECK(nmf::CellIndexForColumn("| a | b | c |", 6) == 1);
    CHECK(nmf::CellIndexForColumn("| a | b | c |", 11) == 2);
    CHECK(nmf::CellIndexForColumn("a | b", 1) == 0);
    CHECK(nmf::CellIndexForColumn("a | b", 4) == 1);

    CHECK(nmf::Utf8CodepointCount(u8"héllo") == 5);
    CHECK(nmf::IsTableLine("| a |"));
    CHECK(nmf::IsTableLine("a | b"));
    CHECK(!nmf::IsTableLine("a \\| b"));
    CHECK(!nmf::IsTableLine("plain"));
}

void TestInlineFormattingHelpers() {
    CHECK(nmf::ShouldUnwrapMarker("text **", "** more", "**"));
    CHECK(!nmf::ShouldUnwrapMarker("text *", "* more", "**"));
    CHECK(nmf::ShouldUnwrapMarker("*", "*", "*"));
    // The inner edge of a bold span is not italic markers.
    CHECK(!nmf::ShouldUnwrapMarker("**", "**", "*"));
    CHECK(nmf::ShouldUnwrapMarker("~~", "~~", "~~"));
    CHECK(nmf::ShouldUnwrapMarker("`", "`", "`"));
    CHECK(!nmf::ShouldUnwrapMarker("", "", "**"));

    CHECK(nmf::ChangeHeadingLevel("Title", 1) == "# Title");
    CHECK(nmf::ChangeHeadingLevel("# Title", 1) == "## Title");
    CHECK(nmf::ChangeHeadingLevel("###### Title", 1) == "###### Title");
    CHECK(nmf::ChangeHeadingLevel("# Title", -1) == "Title");
    CHECK(nmf::ChangeHeadingLevel("Title", -1) == "Title");
    CHECK(nmf::ChangeHeadingLevel("  ## Indented", 1) == "  ### Indented");
    CHECK(nmf::ChangeHeadingLevel("#nothash", 1) == "# #nothash");

    const auto quoted = nmf::ToggleBlockquoteLines({"one", "", "two"});
    CHECK(quoted[0] == "> one");
    CHECK(quoted[1] == ">");
    CHECK(quoted[2] == "> two");
    const auto unquoted = nmf::ToggleBlockquoteLines(quoted);
    CHECK(unquoted[0] == "one");
    CHECK(unquoted[1] == "");
    CHECK(unquoted[2] == "two");
    const auto nested = nmf::ToggleBlockquoteLines({"> deep"});
    CHECK(nested[0] == "deep");
}

void TestLinkParsing() {
    const std::string line = "See [docs](./docs/notes.md#setup \"Title\") and <https://a.example> or https://b.example/x. End";

    const auto links = nmf::LinksOnLine(line);
    CHECK(links.size() == 3);
    CHECK(links[0].text == "docs");
    CHECK(links[0].target == "./docs/notes.md#setup");
    CHECK(links[1].target == "https://a.example");
    CHECK(links[2].target == "https://b.example/x");  // trailing period trimmed

    const auto atText = nmf::LinkAtPosition(line, 6);
    CHECK(atText && atText->text == "docs");
    CHECK(!nmf::LinkAtPosition("plain words", 3));

    const auto image = nmf::LinksOnLine("![alt](img/pic.png)");
    CHECK(image.size() == 1 && image[0].isImage && image[0].target == "img/pic.png");

    const auto reference = nmf::LinksOnLine("Use [guide][setup] here");
    CHECK(reference.size() == 1 && reference[0].reference == "setup");
    const auto collapsed = nmf::LinksOnLine("Use [setup][] here");
    CHECK(collapsed.size() == 1 && collapsed[0].reference == "setup");

    const std::vector<std::string> doc{"text", "[setup]: https://example.com/setup", "more"};
    const auto resolved = nmf::ResolveReference(doc, "SETUP");
    CHECK(resolved && *resolved == "https://example.com/setup");
    CHECK(!nmf::ResolveReference(doc, "missing"));

    const auto parens = nmf::LinksOnLine("[wiki](https://x.example/A_(b))");
    CHECK(parens.size() == 1 && parens[0].target == "https://x.example/A_(b)");
    const auto bare = nmf::LinksOnLine("(see https://x.example/A_(b)), or https://y.example/*.");
    CHECK(bare.size() == 2 && bare[0].target == "https://x.example/A_(b)" && bare[1].target == "https://y.example/");
}

void TestLinkClassification() {
    using nmf::LinkKind;
    const auto kind = nmf::ClassifyLinkTarget;
    CHECK(kind("https://example.com") == LinkKind::Web);
    CHECK(kind("MAILTO:x@example.com") == LinkKind::Web);
    CHECK(kind("//cdn.example/x.js") == LinkKind::Web);
    CHECK(kind("#section-one") == LinkKind::Anchor);
    CHECK(kind("docs/readme.md") == LinkKind::LocalFile);
    CHECK(kind("..\\up.md") == LinkKind::LocalFile);
    CHECK(kind("C:\\x.md") == LinkKind::LocalFile);
    CHECK(kind("file:///C:/x.exe") == LinkKind::LocalFile);  // opened like any file, never run
    CHECK(kind("tel:+49123") == LinkKind::OtherScheme);
    CHECK(kind("data:image/png;base64,AAAA") == LinkKind::OtherScheme);
    CHECK(kind("ms-settings:about") == LinkKind::OtherScheme);

    const auto path = [](const char* target) { return nmf::SplitLocalTarget(target).path; };
    CHECK(path("my%20file.md#the-part") == "my file.md");
    CHECK(nmf::SplitLocalTarget("my%20file.md#the-part").fragment == "the-part");
    CHECK(path("logo.png?raw=true") == "logo.png");
    CHECK(path("file:///C:/a%20b.md") == "C:/a b.md");
    CHECK(path("file://server/share/a.md") == "//server/share/a.md");
    CHECK(path("100%.md") == "100%.md");

    const std::wstring document = L"C:\\docs\\guide\\a.md";
    CHECK(nmf::ResolveLocalPath(document, "../img/x.png") == std::filesystem::path(L"C:\\docs\\img\\x.png"));
    CHECK(nmf::ResolveLocalPath(document, "D:/x.png") == std::filesystem::path(L"D:\\x.png"));
    CHECK(!nmf::ResolveLocalPath(document, "f\xFC.md").empty());  // must not throw

    CHECK(nmf::IsOnForeignServer(L"\\\\evil\\share\\x.png", document));
    CHECK(!nmf::IsOnForeignServer(L"C:\\x.png", document));
    CHECK(!nmf::IsOnForeignServer(L"\\\\NAS\\img\\x.png", L"\\\\nas\\docs\\a.md"));

    CHECK(nmf::IsViewableDocument(L"C:\\a.PDF") && nmf::IsViewableDocument(L"a.png"));
    CHECK(!nmf::IsViewableDocument(L"a.exe") && !nmf::IsViewableDocument(L"a.pdf.bat") && !nmf::IsViewableDocument(L"C:\\a.pdf:b.exe") && !nmf::IsViewableDocument(L"a.lnk") && !nmf::IsViewableDocument(L"a.html"));
}

void TestLinkCheck() {
    const auto folder = std::filesystem::temp_directory_path() / L"nmf-link-test";
    std::filesystem::create_directories(folder);
    std::ofstream(folder / L"there.md") << "x";
    const nmf::MarkdownDocument document(Lines{
        "# Doc", "",
        "[ok](#setup) [second](#setup-1) [umlaut](#%C3%BCber-uns) [html](#custom) [top](#)", "",
        "[file](there.md#x) [query](there.md?raw=1) [call](tel:123) ![data](data:image/png;base64,AA) <https://x.example>", "",
        "`[code](nope.md)` and `[a][b]`", "",
        "```", "[code](nope.md)", "```", "",
        "## Setup", "", "## Setup", "", u8"## Über uns", "", "<a name=\"custom\"></a>", "",
        "[bad](nope.md) [latin](f%FC.md) [gone](#gone)", "",
        "[![badge](badge.png)](https://x.example)", "",
        "[text][missing] [fine][ref] note[^1]", "", "[ref]: there.md", "[^1]: note",
    });
    const auto report = nmf::CheckDocumentLinks(document, (folder / L"doc.md").wstring());
    std::vector<std::string> found;
    for (const auto& issue : report.issues) {
        found.push_back(std::to_string(issue.line + 1) + " " + issue.reason);
    }
    CHECK(found == Lines({"21 file not found", "21 file not found", "21 no matching heading", "23 file not found", "25 unresolved reference"}));
    CHECK(report.unchecked == 4);
    std::error_code ec;
    std::filesystem::remove_all(folder, ec);
}

void TestPreviewUrls() {
    const std::wstring path = L"C:\\C# notes\\100% \u00FCber\\a b.md";
    const auto url = nmf::PreviewUrl(7, path);
    CHECK(url == "http://0.0.0.1/7/C:/C%23%20notes/100%25%20%C3%BCber/a%20b.md");
    const auto address = nmf::ParsePreviewUrl(nmf::Utf8ToWide(url + "#part"));
    CHECK(address && address->generation == 7 && address->filePath == path && address->fragment == "part");
    const std::wstring network = L"\\\\nas\\docs\\a.md";
    const auto share = nmf::ParsePreviewUrl(nmf::Utf8ToWide(nmf::PreviewUrl(1, network)));
    CHECK(share && share->filePath == network);
    CHECK(!nmf::ParsePreviewUrl(L"https://example.com/7/C:/a.md"));
    CHECK(!nmf::ParsePreviewUrl(L"http://0.0.0.1/favicon.ico"));

    CHECK(nmf::EmbeddableContentType(L"C:\\a.PNG") != nullptr);
    CHECK(nmf::EmbeddableContentType(L"C:\\a.html") == nullptr && nmf::EmbeddableContentType(L"C:\\secrets.txt") == nullptr);
}

void TestHtmlExport() {
    CHECK(nmf::RemoveSourcepos("<p data-sourcepos=\"1:1-2:3\">x</p>") == "<p>x</p>");
    CHECK(nmf::RemoveSourcepos("<h1 id=\"a\" data-sourcepos=\"1:1-1:5\">T</h1><p data-sourcepos=\"3:1-3:2\">b</p>")
           == "<h1 id=\"a\">T</h1><p>b</p>");
    CHECK(nmf::RemoveSourcepos("<p>no attrs</p>") == "<p>no attrs</p>");

    const auto upper = [](const std::string& url) -> std::optional<std::string> { return url == "a&b.png" ? std::optional<std::string>("X\"&Y") : std::nullopt; };
    CHECK(nmf::RewriteUrls("<p><img alt='>' src=\"a&amp;b.png\"><a href=a&amp;b.png>t</a><!-- <img src=\"a&amp;b.png\"> --><b title=\"a&amp;b.png\">", upper)
          == "<p><img alt='>' src=\"X&quot;&amp;Y\"><a href=\"X&quot;&amp;Y\">t</a><!-- <img src=\"a&amp;b.png\"> --><b title=\"a&amp;b.png\">");
    CHECK(nmf::RewriteUrls("a < b <", upper) == "a < b <");

    const std::string page = "<img src=\"img/a%20b.png\"><a href=\"#x\">x</a><a href=\"https://x.example\">y</a>";
    CHECK(nmf::RebaseRelativeUrls(page, L"C:\\docs\\src", L"C:\\docs\\out")
          == "<img src=\"../src/img/a%20b.png\"><a href=\"#x\">x</a><a href=\"https://x.example\">y</a>");
    CHECK(nmf::RebaseRelativeUrls("<img src=\"a.png\">", L"C:\\docs", L"D:\\out") == "<img src=\"file:///C:/docs/a.png\">");

    const std::string fragment = "<h1>Title</h1><p>Body &amp; more</p>";
    const auto payload = nmf::BuildClipboardHtml(fragment);
    // Offsets in the header must point exactly at the fragment.
    const auto readOffset = [&](const char* key) {
        const auto position = payload.find(key);
        CHECK(position != std::string::npos);
        return static_cast<size_t>(std::stoul(payload.substr(position + strlen(key), 10)));
    };
    const auto startFragment = readOffset("StartFragment:");
    const auto endFragment = readOffset("EndFragment:");
    const auto endHtml = readOffset("EndHTML:");
    CHECK(payload.substr(startFragment, endFragment - startFragment) == fragment);
    CHECK(endHtml == payload.size());
    CHECK(payload.find("<!--StartFragment-->") + strlen("<!--StartFragment-->") == startFragment);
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
    CHECK(toc.size() == 3);
    CHECK(toc[0] == "- [Alpha](#alpha)");
    CHECK(toc[1] == "  - [Sub](#sub)");
    CHECK(toc[2] == "- [Alpha](#alpha-1)");  // GitHub duplicate suffix

    bool changed = false;
    const auto inserted = nmf::UpdateToc(doc, 2, changed);
    CHECK(changed);
    CHECK(inserted[2] == nmf::kTocStartMarker);
    CHECK(inserted[3] == "- [Alpha](#alpha)");
    CHECK(inserted[6] == nmf::kTocEndMarker);

    // Second update on the result is idempotent.
    bool changedAgain = true;
    const auto updated = nmf::UpdateToc(inserted, 0, changedAgain);
    CHECK(!changedAgain);
    CHECK(updated == inserted);

    // Anchors match the headings in any language, and the skipped title counts.
    CHECK(nmf::BuildTocLines({"# Install", "## Install", u8"## Über uns", u8"## 你好"}) == Lines({"- [Install](#install-1)", u8"- [Über uns](#über-uns)", u8"- [你好](#你好)"}));
    // Front matter contributes no entry and is never split.
    const Lines yaml{"---", "title: My doc", "---", "# Doc", "## One"};
    CHECK(nmf::BuildTocLines(yaml) == Lines({"- [One](#one)"}));
    CHECK(nmf::UpdateToc(yaml, 0, changed)[3] == nmf::kTocStartMarker);
    // Text is escaped only where Markdown would read it as markup.
    CHECK(nmf::BuildTocLines({"## `List<T>` and `snake_case`", "## 2 * 3 [x"}) == Lines({"- [List\\<T> and snake_case](#listt-and-snake_case)", "- [2 \\* 3 \\[x](#2--3-x)"}));
    // Markers inside a code sample are not markers.
    const Lines sample{"## A", "", "```", "<!-- toc -->", "<!-- /toc -->", "```"};
    CHECK(nmf::UpdateToc(sample, 0, changed)[0] == nmf::kTocStartMarker);
}

void TestDocumentCleanup() {
    const std::vector<std::string> input{
        "# Title   ",
        "line with break  ",
        "second line",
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

    CHECK(cleaned[0] == "# Title");                    // trailing ws gone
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
        CHECK(line != "* star item");
        CHECK(line != "+ plus item");
    }
    CHECK(foundBreak);
    CHECK(foundStar);

    // bullets normalized; "+" started a second list, which stays separate
    CHECK(std::find(cleaned.begin(), cleaned.end(), "- star item") != cleaned.end());
    CHECK(std::find(cleaned.begin(), cleaned.end(), "* plus item") != cleaned.end());
    CHECK(std::find(cleaned.begin(), cleaned.end(), "  - nested star") != cleaned.end());

    // triple blank collapsed to one, blank inserted around headings
    for (size_t index = 1; index < cleaned.size(); ++index) {
        CHECK(!(cleaned[index].empty() && cleaned[index - 1].empty()));
    }
    const auto next = std::find(cleaned.begin(), cleaned.end(), "## Next");
    CHECK(next != cleaned.end());
    CHECK((next - 1)->empty());
    CHECK((next + 1)->empty());

    // table formatted
    CHECK(std::find(cleaned.begin(), cleaned.end(), "| a   | b   |") != cleaned.end());

    // exactly one final line break
    CHECK(cleaned.size() > 1 && cleaned.back().empty() && !cleaned[cleaned.size() - 2].empty());
}

Lines ApplyEdits(Lines lines, const std::vector<nmf::LineEdit>& edits) {
    for (auto edit = edits.rbegin(); edit != edits.rend(); ++edit) {
        const auto position = lines.begin() + edit->line;
        if (edit->kind == nmf::LineEdit::Kind::Change) {
            *position = edit->text;
        } else if (edit->kind == nmf::LineEdit::Kind::Insert) {
            lines.insert(position, edit->text);
        } else {
            lines.erase(position);
        }
    }
    return lines;
}

void TestLineDiff() {
    using Kind = nmf::LineEdit::Kind;
    const Lines before{"# T", "", "* one", "* two", "", "", "", "text", "# H  ", "x"};
    const Lines after{"# T", "", "- one", "- two", "", "text", "", "# H", "", "x", ""};
    const auto edits = nmf::DiffLines(before, after);
    CHECK(ApplyEdits(before, edits) == after);
    // Lines are edited in place, so whatever is attached to them stays.
    std::vector<std::pair<Kind, int>> steps;
    for (const auto& edit : edits) {
        steps.emplace_back(edit.kind, edit.line);
    }
    CHECK(steps == (std::vector<std::pair<Kind, int>>{{Kind::Change, 2}, {Kind::Change, 3}, {Kind::Remove, 5}, {Kind::Remove, 6}, {Kind::Insert, 8}, {Kind::Change, 8}, {Kind::Insert, 9}, {Kind::Insert, 10}}));

    CHECK(nmf::DiffLines(before, before).empty());
    // A long insertion must not make the lines after it look rewritten.
    Lines grown = before;
    grown.insert(grown.begin() + 2, 500, "new");
    const auto inserted = nmf::DiffLines(before, grown);
    CHECK(inserted.size() == 500 && inserted.back().kind == Kind::Insert && inserted.back().line == 2);
    CHECK(ApplyEdits({""}, nmf::DiffLines({""}, {"a", "b"})) == Lines({"a", "b"}));
    CHECK(ApplyEdits({"a", "b"}, nmf::DiffLines({"a", "b"}, {""})) == Lines({""}));
}

// Formatting may change the source, never the page.
void CheckSameRendering(const Lines& input) {
    const auto render = [](const Lines& lines) { return nmf::RemoveSourcepos(nmf::MarkdownDocument(lines).RenderHtml()); };
    const auto cleaned = nmf::CleanupDocumentLines(input, nmf::CleanupOptions{});
    CHECK(render(cleaned) == render(input));
    CHECK(nmf::CleanupDocumentLines(cleaned, nmf::CleanupOptions{}) == cleaned);
}

void TestDocumentCleanupKeepsRendering() {
    const auto clean = [](const Lines& lines) { return nmf::CleanupDocumentLines(lines, nmf::CleanupOptions{}); };
    CHECK(clean({"* * *", ""}) == Lines({"* * *", ""}));
    const Lines nested{"````md", "```sh", "* star", "# comment   ", "", "", "x", "```", "````", ""};
    CHECK(clean(nested) == nested);
    const Lines tilde{"~~~", "```", "* star", "~~~", ""};
    CHECK(clean(tilde) == tilde);
    const Lines indented{"para", "", "    # comment", "    a | b", "    --|--", "    1 | 2", ""};
    CHECK(clean(indented) == indented);
    const Lines yaml{"---", "# comment", "body: |", "  a", "", "", "  b", "---", ""};
    CHECK(clean(yaml) == yaml);
    const Lines html{"<pre>", "* star  ", "", "", "x", "</pre>", ""};
    CHECK(clean(html) == html);
    const Lines tight{"- item", "  ```", "  code", "  ```", "- next", ""};
    CHECK(clean(tight) == tight);
    CHECK(clean({"* a", "", "- b", ""}) == Lines({"- a", "", "* b", ""}));  // still two lists
    const Lines underlined{"#hashtag  ", "foo", "---", "bar", ""};
    CHECK(clean(underlined) == underlined);
    CHECK(clean({"foo  ", "---", "bar", ""}) == Lines({"foo", "---", "bar", ""}));
    const Lines unclosed{"* y", "  ```", "", "## foo", ""};
    CHECK(clean(clean(unclosed)) == clean(unclosed));

    CheckSameRendering({"text", "* * *", "more  ", "text", "", "+ a", "+ b", "", "* c", "  * d"});
    CheckSameRendering({"intro  ", "more", "| a | b |", "|--|:-:|", "| 1 | 2 | 3 |", "bar"});
    CheckSameRendering({"- | a | b |", "  |---|---|", "  | 1 | 2 |", "", "> * q", "> * r"});
    CheckSameRendering({"a `code  ", "span` b", "", "Foo  ", "bar", "==="});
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
    CHECK(frontmatter.present && frontmatter.endLine == 2);

    const auto stats = nmf::ComputeStats(nmf::MarkdownDocument(lines));
    // Heading + "One two three." + "Vier fünf." = 1 + 3 + 2 = 6 words.
    CHECK(stats.words == 6);
    CHECK(stats.readingMinutes == 1);
    CHECK(stats.characters > 0);

    CHECK(!nmf::DetectFrontmatter({"# No front matter"}).present);
    CHECK(!nmf::DetectFrontmatter({"---", "never: closed"}).present);
    CHECK(!nmf::DetectFrontmatter({"---", "Just text between two rules", "---"}).present);
    CHECK(nmf::DetectFrontmatter({"---", "# only a comment", "---"}).present);

    const auto splitCrlf = nmf::SplitLines("a\r\nb\nc\rd");
    CHECK(splitCrlf.size() == 4);
    CHECK(splitCrlf[0] == "a" && splitCrlf[1] == "b" && splitCrlf[2] == "c" && splitCrlf[3] == "d");
}

void TestBreadcrumb() {
    const auto outline = nmf::MarkdownOutline::Parse("# One\n\ntext\n\n## Two\n\nmore\n\n### Three\n\nend\n\n## Late\n");
    const auto atThree = nmf::BreadcrumbChain(outline.Headings(), 9);
    CHECK(atThree.size() == 3);
    CHECK(atThree[0] == "One" && atThree[1] == "Two" && atThree[2] == "Three");
    const auto atLate = nmf::BreadcrumbChain(outline.Headings(), 12);
    CHECK(atLate.size() == 2);
    CHECK(atLate[1] == "Late");
    const auto atTop = nmf::BreadcrumbChain(outline.Headings(), 0);
    CHECK(atTop.size() == 1 && atTop[0] == "One");
}

void TestFrontmatterRendering() {
    nmf::MarkdownRenderer renderer;
    const auto rendered = renderer.Render("---\ntitle: Hi\ntags: [a, b]\n---\n\n# Real Heading\n");
    CHECK(rendered.bodyHtml.find("nmf-frontmatter") != std::string::npos);
    CHECK(rendered.bodyHtml.find("title: Hi") != std::string::npos);
    // Heading keeps its original (blanked-line-preserving) source line: line 6 -> sourcepos 6.
    CHECK(rendered.bodyHtml.find("<h1 id=\"real-heading\" data-sourcepos=\"6:1-") != std::string::npos);
    // No stray <hr> from the --- delimiters.
    CHECK(rendered.bodyHtml.find("<hr") == std::string::npos);
}

void TestRendererThemes() {
    nmf::MarkdownRenderer renderer;
    const std::string markdown = "# T\n\n```cpp\nint x;\n```\n";

    const auto autoTheme = renderer.Render(markdown);
    CHECK(autoTheme.documentHtml.find("color-scheme: light dark") != std::string::npos);
    CHECK(autoTheme.documentHtml.find("@media (prefers-color-scheme: dark)") != std::string::npos);
    CHECK(autoTheme.documentHtml.find(".hljs-keyword") != std::string::npos);

    renderer.SetTheme("dark");
    const auto dark = renderer.Render(markdown);
    CHECK(dark.documentHtml.find("color-scheme: dark") != std::string::npos);
    CHECK(dark.documentHtml.find("@media (prefers-color-scheme: dark)") == std::string::npos);
    CHECK(dark.documentHtml.find("background: #1f1f1f") != std::string::npos);

    renderer.SetTheme("light");
    const auto light = renderer.Render(markdown);
    CHECK(light.documentHtml.find("color-scheme: light") != std::string::npos);
    CHECK(light.documentHtml.find("#1f1f1f") == std::string::npos);

    renderer.SetTheme("bogus");  // falls back to auto
    const auto fallback = renderer.Render(markdown);
    CHECK(fallback.documentHtml.find("color-scheme: light dark") != std::string::npos);

    renderer.SetCustomCss("body { letter-spacing: 1px; }");
    const auto custom = renderer.Render(markdown);
    CHECK(custom.documentHtml.find("/* user custom css */") != std::string::npos);
    CHECK(custom.documentHtml.find("letter-spacing: 1px") != std::string::npos);
}

void TestWebViewUserDataFolder() {
    const auto folder = nmf::DefaultWebViewUserDataFolder().wstring();
    CHECK(folder.find(L"NppMarkdownFeatures") != std::wstring::npos);
    CHECK(folder.find(L"WebView2") != std::wstring::npos);
    CHECK(folder.find(L"Program Files") == std::wstring::npos);
}

void TestSplitExtensions() {
    using Extensions = std::vector<std::wstring>;
    CHECK((nmf::SplitExtensions(L".md, .markdown") == Extensions{L".md", L".markdown"}));
    CHECK((nmf::SplitExtensions(L" MD,,mdx ,") == Extensions{L".md", L".mdx"}));
    CHECK((nmf::SplitExtensions(L"*.md; *.txt") == Extensions{L".md", L".txt"}));
    CHECK((nmf::SplitExtensions(L".md .rmd") == Extensions{L".md", L".rmd"}));
    CHECK((nmf::SplitExtensions(L"") == Extensions{L".md", L".markdown"}));
    CHECK((nmf::SplitExtensions(L" ;, *") == Extensions{L".md", L".markdown"}));
}

// Draws the settings page into a bitmap and uses it the way a person would.
class SettingsPageUser {
public:
    explicit SettingsPageUser(float height = 900) : size_{nmf::SettingsPage::kWidth, height} {
        Look();
    }

    // Until nothing moves any more. Returns true when a setting was changed.
    bool Look(nmf::kit::Ui::Input input = {}, int frames = 100) {
        bool changed = false;
        bool moving = true;
        for (int frame = 0; moving && frame < frames; ++frame) {
            const RECT area{0, 0, static_cast<LONG>(size_.w), static_cast<LONG>(size_.h)};
            const HDC dc = buffer_.prepare(nullptr, area.right, area.bottom);
            if (dc == nullptr || !canvas_.begin(dc, area, 1.0f)) {
                CHECK(!"the page can be drawn");
                return false;
            }
            const auto colors = nmf::kit::UiColors::from(nmf::kit::rgb(0x202020), nmf::kit::rgb(0xE0E0E0), nmf::kit::rgb(0x0078D4));
            ui.begin(canvas_, size_, colors, input, time_ += 0.05);
            changed |= page.Draw(ui, size_, settings);
            moving = ui.end();
            canvas_.end();
            lostTextEdit |= ui.textEdit() && !ui.textEditShown();
            input = {};
        }
        return changed;
    }
    const nmf::kit::WidgetInfo& Find(const std::wstring& name) {
        const auto& widgets = ui.widgets();
        const auto found = std::find_if(widgets.begin(), widgets.end(), [&name](const auto& widget) { return widget.name == name; });
        static const nmf::kit::WidgetInfo none;
        return found == widgets.end() ? none : *found;
    }
    bool Click(const std::wstring& name) {
        nmf::kit::Ui::Input input;
        input.mouse = Find(name).area.center();
        input.pressed = input.down = true;
        const bool changed = Look(input);
        input.pressed = input.down = false;
        input.released = true;
        return Look(input) || changed;
    }
    bool Press(int key, bool shift = false) {
        nmf::kit::Ui::Input input;
        input.key = key;
        input.shift = shift;
        return Look(input);
    }
    bool Type(wchar_t letter) {
        nmf::kit::Ui::Input input;
        input.letter = letter;
        return Look(input);
    }
    bool Perform(const std::wstring& name, std::optional<double> number, std::optional<std::wstring> text) {
        ui.perform({Find(name).id, number, text});
        return Look();
    }
    void Focus(const std::wstring& name) {
        ui.perform({Find(name).id, {}, {}, true});
        Look();
    }
    std::wstring Focused() {
        const auto& widgets = ui.widgets();
        const auto found = std::find_if(widgets.begin(), widgets.end(), [this](const auto& widget) { return widget.id == ui.focused(); });
        return found == widgets.end() ? L"" : found->name;
    }

    nmf::AppSettings settings;
    nmf::SettingsPage page{L"C:\\Notepad++\\settings.json"};
    nmf::kit::Ui ui;
    bool lostTextEdit{};  // the window would have closed it

private:
    nmf::kit::Canvas canvas_;
    nmf::kit::BackBuffer buffer_;
    nmf::kit::Size size_;
    double time_{1.0};
};

void TestSettingsPageShowsAndChangesEverySetting() {
    SettingsPageUser user;
    auto& view = user.settings.markdownView;
    CHECK(user.Find(L"Last used view").on);
    CHECK(user.Find(L"Markdown extensions").value == L".md, .markdown");
    CHECK(user.Find(L"Follow Windows").on);
    CHECK(user.Find(L"Zoom").value == L"100%");

    CHECK(user.Click(L"Preview") && view.startupMode == nmf::StartupMode::Rendered);
    CHECK(user.Click(L"Source") && view.startupMode == nmf::StartupMode::Raw);
    CHECK(user.Click(L"Last used view") && view.startupMode == nmf::StartupMode::LastUsed);
    CHECK(user.Click(L"Dark") && view.theme == L"dark");
    CHECK(user.Click(L"Light") && view.theme == L"light");
    CHECK(user.Click(L"Follow Windows") && view.theme == L"auto");
    CHECK(!user.Click(L"Follow Windows"));

    const std::vector<std::pair<std::wstring, bool*>> switches{
        {L"Continue lists", &user.settings.listEditing.smartEnter},
        {L"Tab through tables", &user.settings.tableEditing.smartTab},
        {L"Paste web addresses as links", &user.settings.linkTools.pasteUrlAsLink},
        {L"Document outline", &user.settings.outline.visible},
        {L"Status bar details", &user.settings.statusBar.stats},
    };
    for (const auto& [name, value] : switches) {
        const bool before = *value;
        CHECK(user.Find(name).on == before);
        CHECK(user.Click(name) && *value != before && user.Find(name).on != before);
        CHECK(user.Press(VK_SPACE) && *value == before);  // the click has left the focus there
    }

    CHECK(user.Perform(L"Zoom", 130, std::nullopt) && view.zoom == 1.25);
    CHECK(user.Find(L"Zoom").value == L"125%");
    view.zoom = 1.07;  // set by an earlier version or in the file
    CHECK(!user.Look() && user.Find(L"Zoom").value == L"107%");
    CHECK(user.Perform(L"Zoom", 106, std::nullopt) && view.zoom == 1.0);
    // Screen readers go up and down by 10 or 50 and must not get stuck.
    for (const int step : {10, -10, 50, -50}) {
        const double end = step > 0 ? 5.0 : 0.25;
        for (int i = 0; i < 20 && view.zoom != end; ++i) {
            user.Perform(L"Zoom", view.zoom * 100 + step, std::nullopt);
        }
        CHECK(view.zoom == end);
    }
}

void TestSettingsPageTextFields() {
    SettingsPageUser user;
    auto& view = user.settings.markdownView;
    CHECK(!user.Click(L"Markdown extensions"));
    CHECK(user.ui.textEdit() && user.ui.textEdit()->text == L".md, .markdown");
    user.ui.finishText(L"md; TXT");
    CHECK(user.Look() && user.Find(L"Markdown extensions").value == L".md, .txt");
    user.Click(L"Markdown extensions");
    user.ui.cancelText();
    CHECK(!user.Look() && user.Find(L"Markdown extensions").value == L".md, .txt");
    user.Click(L"Markdown extensions");
    CHECK(user.Perform(L"Markdown extensions", std::nullopt, L".mkd") && !user.ui.textEdit());  // or the old text would come back
    CHECK(user.Find(L"Markdown extensions").value == L".mkd");

    const auto file = std::filesystem::temp_directory_path() / L"nmf-settings-page.css";
    std::ofstream(file) << "body {}";
    CHECK(user.Find(L"Remove the custom CSS file").id == 0);
    CHECK(user.Perform(L"Custom CSS file", std::nullopt, L" \"" + file.wstring() + L"\" ") && view.customCssPath == file.wstring());
    CHECK(user.Find(L"Custom CSS file").help != L"This file does not exist");
    std::filesystem::remove(file);
    user.page.CheckFiles();
    user.Look();
    CHECK(user.Find(L"Custom CSS file").help == L"This file does not exist");
    CHECK(user.Click(L"Remove the custom CSS file") && view.customCssPath.empty());

    view.customCssPath = file.wstring();
    user.Look();
    user.Focus(L"Remove the custom CSS file");
    CHECK(user.Press(VK_RETURN) && view.customCssPath.empty() && user.Focused() == L"Custom CSS file");
}

void TestSettingsPageKeyboardAndButtons() {
    SettingsPageUser user;
    auto& view = user.settings.markdownView;
    const std::vector<std::wstring> stops{
        L"Last used view", L"Markdown extensions", L"Follow Windows", L"Zoom", L"Custom CSS file", L"Browse\u2026", L"Continue lists",
        L"Tab through tables", L"Paste web addresses as links", L"Document outline", L"Status bar details", L"Settings file", L"GitHub",
    };
    for (const auto& stop : stops) {
        user.Press(VK_TAB);
        CHECK(user.Focused() == stop);
    }
    user.Press(VK_TAB);
    CHECK(user.Press(VK_RIGHT) && view.startupMode == nmf::StartupMode::Raw && user.Focused() == L"Source");
    user.Press(VK_TAB, true);
    CHECK(user.Focused() == L"GitHub");

    // From a choice that is not selected, Tab leaves the row as well.
    nmf::kit::Ui::Input mouse;
    mouse.mouse = user.Find(L"Dark").area.center();
    mouse.pressed = mouse.down = true;
    user.Look(mouse);
    mouse = {};
    mouse.released = true;
    CHECK(!user.Look(mouse) && view.theme == L"auto");
    user.Press(VK_TAB);
    CHECK(user.Focused() == L"Zoom");
    user.Focus(L"Light");
    user.Press(VK_TAB, true);
    CHECK(user.Focused() == L"Markdown extensions");
    user.Press(VK_TAB, true);
    user.Press(VK_TAB, true);
    CHECK(user.Focused() == L"GitHub");

    using Request = nmf::SettingsPage::Request;
    CHECK(user.page.TakeRequest() == Request::None);
    CHECK(!user.Press(VK_RETURN) && user.page.TakeRequest() == Request::OpenWebsite);
    CHECK(!user.Click(L"Settings file") && user.page.TakeRequest() == Request::ShowSettingsFile);
    CHECK(!user.Click(L"Browse\u2026") && user.page.TakeRequest() == Request::BrowseForCss);

    // The slider keeps the arrow keys, Home and End for itself.
    user.Press(VK_TAB, true);
    user.Press(VK_TAB, true);
    CHECK(user.Focused() == L"Zoom");
    CHECK(user.Press(VK_RIGHT) && view.zoom == 1.1);
    CHECK(user.Press(VK_END) && view.zoom == 5.0);
    CHECK(user.Press(VK_HOME) && view.zoom == 0.25);
}

void TestSettingsPageInLowWindow() {
    SettingsPageUser user(300);
    CHECK(!user.Find(L"Status bar details").visible());
    user.Press(VK_END);
    CHECK(user.Find(L"Status bar details").visible());
    CHECK(user.Click(L"Status bar details") && !user.settings.statusBar.stats);
    user.Press(VK_HOME);
    CHECK(user.Find(L"Last used view").visible() && !user.Find(L"Status bar details").visible());
    for (int i = 0; i < 9; ++i) {  // the page follows the focus
        user.Press(VK_TAB);
        const auto focused = user.Focused();
        CHECK(user.Find(focused).visible());
    }

    // Also when Tab comes faster than the page moves.
    nmf::kit::Ui::Input tab;
    tab.key = VK_TAB;
    for (int count = 13; count <= 26; ++count) {
        SettingsPageUser hasty(280);
        for (int i = 0; i < count; ++i) {
            hasty.Look(tab, 1);
        }
        hasty.Look();
        const auto& focused = hasty.Find(hasty.Focused());
        CHECK(!focused.scrolls || (focused.area.y >= 0 && focused.area.bottom() <= 280 - nmf::SettingsPage::kFooterHeight));
    }

    // A letter opens a field that is out of sight and brings it back.
    user.Focus(L"Markdown extensions");
    user.Press(VK_END);
    CHECK(!user.Find(L"Markdown extensions").visible());
    CHECK(!user.Type(L'x') && user.ui.textEdit() && !user.lostTextEdit);
    CHECK(user.Find(L"Markdown extensions").visible());
    nmf::kit::Ui::Input wheel;
    wheel.mouse = {100, 100};
    wheel.wheel = -20;
    user.Look(wheel);
    CHECK(user.lostTextEdit);
}

}  // namespace

int main() {
    TestExtensionDetection();
    TestSettingsDefaultsAndRoundTrip();
    TestSplitExtensions();
    TestTextDecoding();
    TestMarkdownRender();
    TestMarkdownRenderSourcepos();
    TestMarkdownRenderTaskListAndFootnotes();
    TestMarkdownRenderMermaid();
    TestMarkdownOutline();
    TestMarkdownOutlineSetextAndInline();
    TestSlugs();
    TestBlockMap();
    TestHtmlEscape();
    TestScrollTargets();
    TestFeatureToggle();
    TestListItemParsing();
    TestListContinuation();
    TestToggleTaskCheckbox();
    TestRenumberList();
    TestThematicBreaksAreNotLists();
    TestTableParsingAndFormatting();
    TestTableColumnOps();
    TestTableCellGeometry();
    TestInlineFormattingHelpers();
    TestLinkParsing();
    TestLinkClassification();
    TestLinkCheck();
    TestPreviewUrls();
    TestHtmlExport();
    TestTocGeneration();
    TestLineDiff();
    TestDocumentCleanup();
    TestDocumentCleanupKeepsRendering();
    TestDocumentStats();
    TestBreadcrumb();
    TestFrontmatterRendering();
    TestRendererThemes();
    TestWebViewUserDataFolder();
    TestSettingsPageShowsAndChangesEverySetting();
    TestSettingsPageTextFields();
    TestSettingsPageKeyboardAndButtons();
    TestSettingsPageInLowWindow();
    if (g_failures != 0) {
        std::cerr << g_failures << " check(s) failed\n";
        return 1;
    }
    std::cout << "nmf_tests passed\n";
    return 0;
}

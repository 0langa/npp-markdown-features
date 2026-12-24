#include "core/MarkdownViewFeature.h"

#include "core/Strings.h"

#include <functional>
#include <utility>

namespace nmf {

MarkdownViewFeature::MarkdownViewFeature(
    ReadTextCallback readText,
    ReadViewportCallback readRawViewport,
    ReadRenderedTargetCallback readRenderedTarget,
    ReadFirstVisibleLineCallback readFirstVisibleLine,
    ShowHtmlCallback showHtml,
    HideCallback hide,
    SetViewportCallback setRawViewport,
    StatusCallback status)
    : readText_(std::move(readText)),
      readRawViewport_(std::move(readRawViewport)),
      readRenderedTarget_(std::move(readRenderedTarget)),
      readFirstVisibleLine_(std::move(readFirstVisibleLine)),
      showHtml_(std::move(showHtml)),
      hide_(std::move(hide)),
      setRawViewport_(std::move(setRawViewport)),
      status_(std::move(status)) {}

std::wstring MarkdownViewFeature::Id() const {
    return L"markdownView";
}

std::wstring MarkdownViewFeature::DisplayName() const {
    return L"Markdown View";
}

void MarkdownViewFeature::LoadSettings(const AppSettings& settings) {
    settings_ = settings.markdownView;
    renderedMode_ = settings_.startupMode == StartupMode::Rendered
        || (settings_.startupMode == StartupMode::LastUsed && settings_.lastMode == DisplayMode::Rendered);
    ApplyRendererSettings();
}

void MarkdownViewFeature::SaveSettings(AppSettings& settings) const {
    settings.markdownView = settings_;
    settings.markdownView.lastMode = renderedMode_ ? DisplayMode::Rendered : DisplayMode::Raw;
}

void MarkdownViewFeature::OnCommand(PluginCommand command, const ActiveDocument& document) {
    if (command == PluginCommand::RefreshRenderedView) {
        ApplyDocument(document, RenderReason::Refresh);
        return;
    }
    if (command != PluginCommand::ToggleRenderedView) {
        return;
    }
    if (!renderedMode_) {
        renderedMode_ = true;
        ApplyDocument(document, RenderReason::Toggle);
        return;
    }
    const auto target = hide_();
    const bool wasShown = hasRenderedDocument_;
    renderedMode_ = false;
    hasRenderedDocument_ = false;
    if (wasShown && IsMarkdown(document)) {
        setRawViewport_(document, target);
        closed_ = {document.path, lastRenderedHash_, readFirstVisibleLine_(document), target};
    }
}

void MarkdownViewFeature::OnDocumentChanged(const ActiveDocument& document) {
    ApplyDocument(document, RenderReason::DocumentChanged);
}

void MarkdownViewFeature::OnFileSaved(const ActiveDocument& document) {
    ApplyDocument(document, RenderReason::Refresh);
}

bool MarkdownViewFeature::IsRenderedMode() const {
    return renderedMode_;
}

const MarkdownViewSettings& MarkdownViewFeature::Settings() const {
    return settings_;
}

void MarkdownViewFeature::UpdateSettings(MarkdownViewSettings settings) {
    settings_ = std::move(settings);
    ApplyRendererSettings();
}

void MarkdownViewFeature::OnPreviewUnavailable() {
    hide_();
    renderedMode_ = false;
    hasRenderedDocument_ = false;
}

void MarkdownViewFeature::ApplyRendererSettings() {
    renderer_.SetTheme(WideToUtf8(settings_.theme));
    renderer_.SetCustomCss(ReadTextFile(settings_.customCssPath));
}

void MarkdownViewFeature::ApplyDocument(const ActiveDocument& document, RenderReason reason) {
    if (!renderedMode_ || !IsMarkdown(document) || document.scintilla == nullptr) {
        hide_();
        hasRenderedDocument_ = false;
        return;
    }

    try {
        const auto markdown = readText_(document);
        const auto hash = std::hash<std::string>{}(markdown);
        const bool sameDocument = hasRenderedDocument_ && document.path == lastRenderedPath_;
        if (reason == RenderReason::DocumentChanged && sameDocument && hash == lastRenderedHash_) {
            return;
        }
        // Rendering the open document again keeps the preview where it is; any
        // other document starts at its editor position.
        const auto target = reason == RenderReason::Refresh && sameDocument ? readRenderedTarget_(document) : EditorPosition(document, hash);
        const auto rendered = renderer_.Render(markdown);
        lastRenderedPath_ = document.path;
        lastRenderedHash_ = hash;
        hasRenderedDocument_ = true;
        showHtml_(document.scintilla, rendered.documentHtml, document.path, target);
    } catch (...) {
        hide_();
        hasRenderedDocument_ = false;
        status_(L"Markdown Features: this file could not be rendered");
    }
}

ScrollTarget MarkdownViewFeature::EditorPosition(const ActiveDocument& document, size_t hash) const {
    const int line = readFirstVisibleLine_(document);
    if (closed_.editorLine == line && closed_.hash == hash && closed_.path == document.path) {
        return closed_.target;
    }
    return TargetForEditorLine(line, readRawViewport_(document));
}

bool MarkdownViewFeature::IsMarkdown(const ActiveDocument& document) const {
    return EndsWithMarkdownExtension(document.path, settings_.extensions);
}

}  // namespace nmf

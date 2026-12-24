#pragma once

#include "core/Feature.h"
#include "core/ScrollSync.h"
#include "rendering/MarkdownRenderer.h"

#include <functional>
#include <optional>

namespace nmf {

class MarkdownViewFeature final : public Feature {
public:
    using ReadTextCallback = std::function<std::string(const ActiveDocument&)>;
    using ReadViewportCallback = std::function<double(const ActiveDocument&)>;
    using ReadRenderedTargetCallback = std::function<ScrollTarget(const ActiveDocument&)>;
    using ReadFirstVisibleLineCallback = std::function<int(const ActiveDocument&)>;
    using ShowHtmlCallback = std::function<void(HWND, const std::string&, const std::wstring&, const ScrollTarget&)>;
    using HideCallback = std::function<ScrollTarget()>;
    using SetViewportCallback = std::function<void(const ActiveDocument&, const ScrollTarget&)>;
    using StatusCallback = std::function<void(const std::wstring&)>;

    MarkdownViewFeature(
        ReadTextCallback readText,
        ReadViewportCallback readRawViewport,
        ReadRenderedTargetCallback readRenderedTarget,
        ReadFirstVisibleLineCallback readFirstVisibleLine,
        ShowHtmlCallback showHtml,
        HideCallback hide,
        SetViewportCallback setRawViewport,
        StatusCallback status);

    std::wstring Id() const override;
    std::wstring DisplayName() const override;
    void LoadSettings(const AppSettings& settings) override;
    void SaveSettings(AppSettings& settings) const override;
    void OnCommand(PluginCommand command, const ActiveDocument& document) override;
    void OnDocumentChanged(const ActiveDocument& document) override;
    void OnFileSaved(const ActiveDocument& document) override;

    bool IsRenderedMode() const;
    const MarkdownViewSettings& Settings() const;
    // Applies new settings without switching between source and preview.
    void UpdateSettings(MarkdownViewSettings settings);
    // Back to the source because the preview cannot be displayed.
    void OnPreviewUnavailable();

private:
    enum class RenderReason {
        Toggle,
        DocumentChanged,
        Refresh,
    };

    // Where the preview was when it was last closed. If the editor has not
    // moved since, reopening continues exactly there.
    struct ClosedPreview {
        std::wstring path;
        size_t hash{0};
        int editorLine{-1};
        ScrollTarget target;
    };

    void ApplyDocument(const ActiveDocument& document, RenderReason reason);
    ScrollTarget EditorPosition(const ActiveDocument& document, size_t hash) const;
    bool IsMarkdown(const ActiveDocument& document) const;
    void ApplyRendererSettings();

    MarkdownViewSettings settings_{};
    bool renderedMode_{false};
    MarkdownRenderer renderer_{};
    std::wstring lastRenderedPath_{};
    size_t lastRenderedHash_{0};
    bool hasRenderedDocument_{false};
    ClosedPreview closed_{};
    ReadTextCallback readText_;
    ReadViewportCallback readRawViewport_;
    ReadRenderedTargetCallback readRenderedTarget_;
    ReadFirstVisibleLineCallback readFirstVisibleLine_;
    ShowHtmlCallback showHtml_;
    HideCallback hide_;
    SetViewportCallback setRawViewport_;
    StatusCallback status_;
};

}  // namespace nmf

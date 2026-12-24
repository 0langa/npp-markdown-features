#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <string>

namespace nmf {

// Remove data-sourcepos attributes from rendered HTML — they are an
// internal scroll-sync detail and just noise in exported documents.
std::string RemoveSourcepos(std::string html);

// Calls `rewrite` with every address in src, href and poster attributes,
// including those in raw HTML, and replaces the ones it returns a value for.
using UrlRewriter = std::function<std::optional<std::string>(const std::string& url)>;
std::string RewriteUrls(const std::string& html, const UrlRewriter& rewrite);

// Keeps relative links working when a page is saved outside the folder of its
// source document.
std::string RebaseRelativeUrls(const std::string& html, const std::filesystem::path& sourceFolder, const std::filesystem::path& targetFolder);

// Build a CF_HTML ("HTML Format") clipboard payload around a UTF-8 HTML
// fragment. Offsets are byte positions as the spec requires.
std::string BuildClipboardHtml(const std::string& htmlFragment);

}  // namespace nmf

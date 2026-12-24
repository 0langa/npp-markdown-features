#pragma once

#include <string>
#include <vector>

namespace nmf {

std::wstring ToLower(std::wstring value);
bool EndsWithMarkdownExtension(const std::wstring& path, const std::vector<std::wstring>& extensions);
std::string WideToUtf8(const std::wstring& value);
std::wstring Utf8ToWide(const std::string& value);  // throws on invalid UTF-8
// Never throws: bytes that are not UTF-8 are read in the system code page.
std::wstring Utf8ToWideLossy(const std::string& value);
std::string AnsiToUtf8(const std::string& bytes);  // from the system code page
std::string Utf8ToAnsi(const std::string& value);
// UTF-8 text of a file in any encoding Notepad++ commonly saves: UTF-8 or
// UTF-16 with or without BOM, otherwise the system code page.
std::string DecodeTextFile(const std::string& bytes);
std::string ReadTextFile(const std::wstring& path);  // empty when it cannot be read
std::wstring Trim(const std::wstring& value);
std::vector<std::wstring> SplitExtensions(const std::wstring& value);
std::wstring JoinExtensions(const std::vector<std::wstring>& extensions);

}  // namespace nmf

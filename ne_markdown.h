#pragma once

#include <windows.h>
#include <string>

std::string NeMarkdown_MdToRtf(const std::wstring& markdown);
std::wstring NeMarkdown_RichEditToMd(HWND hEdit);
std::wstring NeMarkdown_MdToPlainText(const std::wstring& markdown);

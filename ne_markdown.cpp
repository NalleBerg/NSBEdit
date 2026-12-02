#include <windows.h>
#include <richedit.h>
#include "third_party/cmark-gfm/src/cmark-gfm.h"
#include "ne_markdown.h"
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

static std::string NeMd_WideToUtf8(const std::wstring& w)
{
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), NULL, 0, NULL, NULL);
    std::string s(n, '\0');
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, NULL, NULL);
    return s;
}

static std::wstring NeMd_Utf8ToWide(const std::string& s)
{
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), NULL, 0);
    std::wstring w(n, L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), w.data(), n);
    return w;
}

static std::string NeMd_HtmlDecode(const std::string& s)
{
    std::string out = s;
    auto replace = [&](const char* from, const char* to) {
        size_t p = 0;
        while ((p = out.find(from, p)) != std::string::npos) {
            out.replace(p, strlen(from), to);
            p += strlen(to);
        }
    };
    replace("&amp;", "&"); replace("&lt;", "<"); replace("&gt;", ">");
    replace("&quot;", "\""); replace("&#39;", "'"); replace("&nbsp;", " ");
    for (size_t p = 0; (p = out.find("&#", p)) != std::string::npos;) {
        size_t semi = out.find(';', p + 2);
        if (semi == std::string::npos) break;
        std::string digits = out.substr(p + 2, semi - p - 2);
        int code = 0;
        try {
            if (!digits.empty() && digits[0] == 'x')
                code = std::stoi(digits.substr(1), nullptr, 16);
            else
                code = std::stoi(digits, nullptr, 10);
        } catch (...) {
            p = semi + 1;
            continue;
        }
        wchar_t wch = (wchar_t)code;
        wchar_t buf[2] = { wch, L'\0' };
        int len = WideCharToMultiByte(CP_UTF8, 0, buf, 1, NULL, 0, NULL, NULL);
        std::string utf8(len, '\0');
        if (len > 0)
            WideCharToMultiByte(CP_UTF8, 0, buf, 1, utf8.data(), len, NULL, NULL);
        out.replace(p, semi - p + 1, utf8);
        p += utf8.size();
    }
    return out;
}

static std::string NeMd_RtfEscape(const std::wstring& text)
{
    std::string out;
    for (wchar_t c : text) {
        if (c == L'\\' || c == L'{' || c == L'}') {
            out.push_back('\\'); out.push_back((char)c);
        } else if (c == L'\r') {
        } else if (c == L'\n') {
            out += "\\line ";
        } else if (c < 128) {
            out.push_back((char)c);
        } else {
            int code = (int)c;
            if (code >= 0x8000) code -= 0x10000;
            char buf[32];
            snprintf(buf, sizeof(buf), "\\u%d?", code);
            out += buf;
        }
    }
    return out;
}

static std::string NeMd_HtmlToRtf(const std::string& html)
{
    struct HtmlColor { int r, g, b; };
    std::vector<HtmlColor> extraColors;
    auto findOrAddColor = [&](int r, int g, int b) {
        for (size_t n = 0; n < extraColors.size(); ++n) {
            if (extraColors[n].r == r && extraColors[n].g == g && extraColors[n].b == b)
                return (int)n + 2;
        }
        extraColors.push_back({r,g,b});
        return (int)extraColors.size() + 1;
    };
    auto parseHexColor = [](const std::string& s, size_t pos) -> HtmlColor {
        size_t p = s.find('#', pos);
        if (p == std::string::npos) return {0,0,238};
        p++;
        if (p + 6 <= s.size()) {
            int r = std::stoi(s.substr(p,2), nullptr,16);
            int g = std::stoi(s.substr(p+2,2), nullptr,16);
            int b = std::stoi(s.substr(p+4,2), nullptr,16);
            return {r,g,b};
        }
        return {0,0,238};
    };
    for (size_t p = 0; (p = html.find("style=\"", p)) != std::string::npos;) {
        size_t end = html.find('"', p + 7);
        if (end == std::string::npos) break;
        std::string style = html.substr(p + 7, end - p - 7);
        size_t cp = style.find("color:");
        if (cp != std::string::npos) {
            HtmlColor c = parseHexColor(style, cp);
            findOrAddColor(c.r,c.g,c.b);
        }
        p = end + 1;
    }

    std::string out =
        "{\\rtf1\\ansi\\deff0"
        "{\\fonttbl{\\f0 Segoe UI;}{\\f1 Consolas;}}"
        "{\\colortbl;\\red0\\green0\\blue238;";
    for (const HtmlColor& c : extraColors)
        out += "\\red" + std::to_string(c.r) + "\\green" + std::to_string(c.g) +
               "\\blue" + std::to_string(c.b) + ";";
    out += "}"
        "\\uc1\\viewkind4\\pard\\f0\\fs24\\cf0";

    enum class ListType { None, Bullet, Number };
    std::vector<ListType> lists;
    int orderedCounter = 1;
    bool inPre = false;

    for (size_t i = 0; i < html.size();) {
        if (html[i] != '<') {
            size_t j = i;
            while (j < html.size() && html[j] != '<') ++j;
            std::string text = NeMd_HtmlDecode(html.substr(i, j - i));
            if (!inPre) {
                bool onlyWhitespace = true;
                for (char c : text) {
                    if (c != ' ' && c != '\t' && c != '\r' && c != '\n') {
                        onlyWhitespace = false;
                        break;
                    }
                }
                if (onlyWhitespace) {
                    i = j;
                    continue;
                }
            }
            std::wstring wide = NeMd_Utf8ToWide(text);
            out += NeMd_RtfEscape(wide);
            i = j;
            continue;
        }

        size_t end = html.find('>', i);
        if (end == std::string::npos) break;
        std::string tag = html.substr(i + 1, end - i - 1);
        i = end + 1;
        if (!tag.empty() && tag.back() == '/') tag.pop_back();
        std::string low;
        for (char c : tag) low += (char)tolower((unsigned char)c);
        size_t sp = low.find_first_of(" \t");
        std::string name = sp == std::string::npos ? low : low.substr(0, sp);
        bool closing = !name.empty() && name[0] == '/';
        if (closing) name.erase(name.begin());

        if (name == "h1" || name == "h2" || name == "h3" ||
            name == "h4" || name == "h5" || name == "h6") {
            if (closing) {
                out += "\\pard\\plain\\b0\\i0\\strike0\\f0\\fs24\\cf0\\par ";
            } else {
                int size = name == "h1" ? 48 : name == "h2" ? 40 :
                           name == "h3" ? 34 : name == "h4" ? 30 :
                           name == "h5" ? 27 : 25;
                out += "\\pard\\plain\\b\\f0\\fs" + std::to_string(size) + "\\cf0 ";
            }
        } else if (name == "p") {
            if (closing) out += "\\plain\\pard\\b0\\i0\\strike0\\f0\\fs24\\cf0\\par ";
            else out += "\\pard\\plain\\b0\\i0\\strike0\\f0\\fs24\\cf0 ";
        } else if (name == "strong" || name == "b") {
            if (closing) {
                out += "\\b0 ";
            } else {
                out += "\\b ";
            }
        } else if (name == "u") {
            out += closing ? "\\ul0 " : "\\ul ";
        } else if (name == "sub") {
            out += closing ? "\\sub0 " : "\\sub ";
        } else if (name == "sup") {
            out += closing ? "\\sub0\\nosupersub " : "\\super ";
        } else if (name == "mark") {
            out += closing ? "\\highlight0 " : "\\highlight2 ";
        } else if (name == "span") {
            if (closing) {
                out += "\\cf0\\highlight0\\plain ";
            } else {
                size_t stylePos = low.find("style=");
                if (stylePos != std::string::npos) {
                    size_t quotePos = low.find_first_of("\"'", stylePos);
                    if (quotePos != std::string::npos) {
                        char quote = low[quotePos];
                        size_t styleEnd = low.find(quote, quotePos + 1);
                        std::string style = low.substr(quotePos + 1,
                                                        styleEnd == std::string::npos ? std::string::npos :
                                                        styleEnd - quotePos - 1);
                        size_t cp = style.find("color:");
                        if (cp != std::string::npos) {
                            HtmlColor c = parseHexColor(style, cp);
                            int colorIndex = findOrAddColor(c.r,c.g,c.b);
                            out += "\\cf" + std::to_string(colorIndex) + " ";
                        }
                        size_t bg = style.find("background-color:");
                        if (bg != std::string::npos) {
                            HtmlColor c = parseHexColor(style, bg);
                            int colorIndex = findOrAddColor(c.r,c.g,c.b);
                            out += "\\highlight" + std::to_string(colorIndex) + " ";
                        }
                    }
                }
            }
        } else if (name == "em" || name == "i") {
            if (closing) {
                out += "\\i0 ";
            } else {
                out += "\\i ";
            }
        } else if (name == "del" || name == "s") {
            if (closing) {
                out += "\\strike0 ";
            } else {
                out += "\\strike ";
            }
        } else if (name == "code") {
            if (closing) {
                out += "\\plain\\f0\\fs24\\cf0 ";
            } else {
                out += "\\f1\\fs22\\cf1 ";
            }
        } else if (name == "pre") {
            if (closing) { inPre = false; out += "\\plain\\pard\\f0\\fs24\\cf0\\par "; }
            else { inPre = true; out += "\\pard\\f1\\fs22\\cf1 "; }
        } else if (name == "blockquote") {
            out += closing ? "\\par " : "\\pard\\li720 ";
        } else if (name == "br") {
            out += "\\line ";
        } else if (name == "hr") {
            out += "\\pard\\qc\\emdash\\emdash\\emdash\\par";
        } else if (name == "ul") {
            if (!closing) lists.push_back(ListType::Bullet);
            else if (!lists.empty()) lists.pop_back();
        } else if (name == "ol") {
            if (!closing) { lists.push_back(ListType::Number); orderedCounter = 1; }
            else if (!lists.empty()) lists.pop_back();
        } else if (name == "li") {
            if (!closing) {
                out += "\\pard ";
                if (!lists.empty() && lists.back() == ListType::Number) {
                    out += std::to_string(orderedCounter++) + ". ";
                } else {
                    out += "\\bullet ";
                }
            } else {
                out += "\\par ";
            }
        } else if (name == "a") {
            if (!closing) out += "\\cf1\\ul ";
            else out += "\\cf0\\ul0 ";
        }
    }
    out += "}";
    return out;
}

std::string NeMarkdown_MdToRtf(const std::wstring& markdown)
{
    std::string utf8 = NeMd_WideToUtf8(markdown);
    char* html = cmark_markdown_to_html(utf8.c_str(), utf8.size(),
                                        CMARK_OPT_DEFAULT | CMARK_OPT_UNSAFE |
                                        CMARK_OPT_GITHUB_PRE_LANG);
    if (!html) return {};
    std::string rtf = NeMd_HtmlToRtf(html);
    free(html);
    return rtf;
}

std::wstring NeMarkdown_MdToPlainText(const std::wstring& markdown)
{
    std::string utf8 = NeMd_WideToUtf8(markdown);
    cmark_node* doc = cmark_parse_document(utf8.c_str(), utf8.size(),
                                           CMARK_OPT_DEFAULT);
    if (!doc) return markdown;
    char* plain = cmark_render_plaintext(doc, CMARK_OPT_DEFAULT, 0);
    cmark_node_free(doc);
    if (!plain) return markdown;
    std::wstring result = NeMd_Utf8ToWide(plain);
    free(plain);
    while (!result.empty() && (result.back() == L'\r' || result.back() == L'\n'))
        result.pop_back();
    return result;
}

std::wstring NeMarkdown_RichEditToMd(HWND hEdit)
{
    if (!hEdit) return {};
    int len = GetWindowTextLengthW(hEdit);
    std::wstring text(len + 1, L'\0');
    GetWindowTextW(hEdit, text.data(), len + 1);
    text.resize(wcslen(text.c_str()));

    auto escapeMd = [](const std::wstring& s) {
        std::wstring out;
        for (wchar_t c : s) {
            if (c == L'\\' || c == L'`' || c == L'*' || c == L'_' ||
                c == L'{' || c == L'}' || c == L'[' || c == L']' ||
                c == L'<' || c == L'>' || c == L'#') {
                out += L'\\';
            }
            out += c;
        }
        return out;
    };

    std::wstring md;
    size_t pos = 0;
    while (pos < text.size()) {
        size_t lineEnd = text.find(L'\r', pos);
        if (lineEnd == std::wstring::npos) lineEnd = text.find(L'\n', pos);
        if (lineEnd == std::wstring::npos) lineEnd = text.size();

        std::wstring lineText = text.substr(pos, lineEnd - pos);
        if (!lineText.empty()) {
            CHARRANGE lineRange = { (LONG)pos, (LONG)lineEnd };
            SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&lineRange);

            size_t runStart = 0;
            while (runStart < lineText.size()) {
                size_t runEnd = runStart + 1;
                CHARFORMAT2W a = {};
                a.cbSize = sizeof(a);
                CHARRANGE ra = { (LONG)(pos + runStart), (LONG)(pos + runStart + 1) };
                SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&ra);
                SendMessageW(hEdit, EM_GETCHARFORMAT, SCF_SELECTION, (LPARAM)&a);

                for (; runEnd < lineText.size(); ++runEnd) {
                    CHARFORMAT2W b = {};
                    b.cbSize = sizeof(b);
                    CHARRANGE rb = { (LONG)(pos + runEnd), (LONG)(pos + runEnd + 1) };
                    SendMessageW(hEdit, EM_EXSETSEL, 0, (LPARAM)&rb);
                    SendMessageW(hEdit, EM_GETCHARFORMAT, SCF_SELECTION, (LPARAM)&b);
                    if (a.dwEffects != b.dwEffects || a.yHeight != b.yHeight ||
                        wcscmp(a.szFaceName, b.szFaceName) != 0 ||
                        (a.dwEffects & CFE_AUTOCOLOR) != (b.dwEffects & CFE_AUTOCOLOR) ||
                        (!(a.dwEffects & CFE_AUTOCOLOR) && a.crTextColor != b.crTextColor) ||
                        (a.dwEffects & CFE_AUTOBACKCOLOR) != (b.dwEffects & CFE_AUTOBACKCOLOR) ||
                        (!(a.dwEffects & CFE_AUTOBACKCOLOR) && a.crBackColor != b.crBackColor))
                        break;
                }

                std::wstring run = lineText.substr(runStart, runEnd - runStart);
                bool bold = (a.dwEffects & CFE_BOLD) != 0;
                bool italic = (a.dwEffects & CFE_ITALIC) != 0;
                bool strike = (a.dwEffects & CFE_STRIKEOUT) != 0;
                bool underline = (a.dwEffects & CFE_UNDERLINE) != 0;
                bool subscript = (a.dwEffects & CFE_SUBSCRIPT) != 0;
                bool superscript = (a.dwEffects & CFE_SUPERSCRIPT) != 0;
                bool code = _wcsicmp(a.szFaceName, L"Consolas") == 0;
                run = escapeMd(run);
                if (code) run = L"`" + run + L"`";
                if (bold) run = L"**" + run + L"**";
                if (italic) run = L"*" + run + L"*";
                if (strike) run = L"~~" + run + L"~~";
                if (underline) run = L"<u>" + run + L"</u>";
                if (subscript) run = L"<sub>" + run + L"</sub>";
                if (superscript) run = L"<sup>" + run + L"</sup>";
                if (!(a.dwEffects & CFE_AUTOCOLOR) ||
                    !(a.dwEffects & CFE_AUTOBACKCOLOR) ||
                    _wcsicmp(a.szFaceName, L"Segoe UI") != 0 ||
                    a.yHeight != 240) {
                    wchar_t style[256] = L"";
                    swprintf_s(style, L"<span style=\"");
                    std::wstring styled(style);
                    if (!(a.dwEffects & CFE_AUTOCOLOR)) {
                        wchar_t buf[64];
                        swprintf_s(buf, L"color:#%06X;", (unsigned)a.crTextColor & 0xFFFFFF);
                        styled += buf;
                    }
                    if (!(a.dwEffects & CFE_AUTOBACKCOLOR)) {
                        wchar_t buf[64];
                        swprintf_s(buf, L"background-color:#%06X;", (unsigned)a.crBackColor & 0xFFFFFF);
                        styled += buf;
                    }
                    if (_wcsicmp(a.szFaceName, L"Segoe UI") != 0 && a.szFaceName[0]) {
                        wchar_t buf[128];
                        swprintf_s(buf, L"font-family:%s;", a.szFaceName);
                        styled += buf;
                    }
                    if (a.yHeight != 240) {
                        wchar_t buf[64];
                        swprintf_s(buf, L"font-size:%dpt;", a.yHeight / 20);
                        styled += buf;
                    }
                    styled += L"\">";
                    styled += run;
                    styled += L"</span>";
                    run = styled;
                }
                md += run;
                runStart = runEnd;
            }
        }

        while (lineEnd < text.size() && (text[lineEnd] == L'\r' || text[lineEnd] == L'\n'))
            ++lineEnd;
        md += L"\r\n";
        pos = lineEnd;
    }
    return md;
}

/* Original JK2 StringEd VERSION 1 (.sp) compatibility, GPL v2 or later.
 * The format and language order follow OpenJK code/qcommon/strip.cpp.
 * Parsing is bounded and transactional: malformed packages add no strings. */
#ifndef STRINGED_LEGACY_H
#define STRINGED_LEGACY_H

#include <cstring>
#include <map>
#include <string>

namespace LegacyStringEd {
typedef std::map<std::string, std::string> Strings;
static const size_t MAX_FILE_BYTES = 4 * 1024 * 1024;
static const size_t MAX_LINE_BYTES = 8192;

inline std::string Upper(std::string text)
{
    for (size_t i = 0; i < text.size(); ++i)
        if (text[i] >= 'a' && text[i] <= 'z') text[i] -= 'a' - 'A';
    return text;
}

inline void Trim(std::string &text)
{
    const size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) text.clear();
    else text = text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

inline bool Number(const std::string &text, unsigned maximum, unsigned &number)
{
    if (text.empty()) return false;
    number = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] < '0' || text[i] > '9') return false;
        number = number * 10 + (text[i] - '0');
        if (number > maximum) return false;
    }
    return true;
}

inline bool Value(std::string &text)
{
    Trim(text);
    if (!text.empty() && text[0] == '"') {
        const size_t end = text.find_last_of('"');
        if (!end) return false;
        std::string tail = text.substr(end + 1);
        Trim(tail);
        if (!tail.empty() && tail.compare(0, 2, "//")) return false;
        /* Interior quotes are allowed by the original line-based format. */
        text = text.substr(1, end - 1);
    }
    else {
        const size_t comment = text.find("//");
        if (comment != std::string::npos) text.erase(comment);
        Trim(text);
    }
    std::string decoded;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\\' && i + 1 < text.size()) {
            switch (text[i + 1]) {
            case 'n': decoded += '\n'; ++i; continue;
            case 'r': decoded += '\r'; ++i; continue;
            case 't': decoded += ' '; ++i; continue;
            case '"': decoded += '"'; ++i; continue;
            case '\\': decoded += '\\'; ++i; continue;
            default: break;
            }
        }
        decoded += text[i] == '\t' ? ' ' : text[i];
    }
    text.swap(decoded);
    return true;
}

inline int Language(const char *name)
{
    static const char *const names[] = {
        "ENGLISH", "FRENCH", "GERMAN", "BRITISH", "KOREAN",
        "TAIWANESE", "ITALIAN", "SPANISH", "JAPANESE", "LANGUAGE10"
    };
    const std::string language = Upper(name ? name : "");
    for (int i = 0; i < 10; ++i) if (language == names[i]) return i;
    return 0;
}

inline bool Utf8(const std::string &text)
{
    for (size_t i = 0; i < text.size(); ++i) {
        const unsigned char c = (unsigned char)text[i];
        if (c < 0x80) continue;
        const int count = c >= 0xc2 && c <= 0xdf ? 1 :
            c >= 0xe0 && c <= 0xef ? 2 : c >= 0xf0 && c <= 0xf4 ? 3 : 0;
        if (!count || i + count >= text.size()) return false;
        const unsigned char next = (unsigned char)text[i + 1];
        if ((c == 0xe0 && next < 0xa0) || (c == 0xed && next >= 0xa0) ||
            (c == 0xf0 && next < 0x90) || (c == 0xf4 && next >= 0x90)) return false;
        for (int j = 0; j < count; ++j) {
            const unsigned char continuation = (unsigned char)text[++i];
            if (continuation < 0x80 || continuation > 0xbf) return false;
        }
    }
    return true;
}

inline void FixWesternText(std::string &text)
{
    /* Match original StripEd's CP1252 punctuation repair. UTF-8 mod packages
     * and Asian text must retain their multibyte characters unchanged. */
    const bool utf8 = Utf8(text);
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\t') text[i] = ' ';
        else if (text[i] == '\v') text[i] = '.';
        else if (!utf8) switch ((unsigned char)text[i]) {
        case 0x91: case 0x92: text[i] = '\''; break;
        case 0x93: case 0x94: text[i] = '"'; break;
        case 0x85: text[i] = '.'; break;
        case 0x96: case 0x97: text[i] = '-'; break;
        default: break;
        }
        if (text[i] == '?' && i + 1 < text.size() && text[i + 1] == '.') text[i + 1] = ' ';
    }
}

inline bool Parse(const char *data, size_t length, const char *language, Strings &out)
{
    if (!data || !length || length > MAX_FILE_BYTES || std::memchr(data, 0, length))
        return false;
    const int selected = Language(language);
    std::string package, reference, translations[10];
    Strings entries, result;
    bool version = false, haveCount = false, awaitingBrace = false, inEntry = false;
    bool indices[256] = { false };
    unsigned declared = 0, count = 0;
    size_t offset = 0;
    if (length >= 3 && (unsigned char)data[0] == 0xef &&
        (unsigned char)data[1] == 0xbb && (unsigned char)data[2] == 0xbf) offset = 3;

    while (offset < length) {
        size_t end = offset;
        while (end < length && data[end] != '\n' && data[end] != '\r') ++end;
        if (end - offset >= MAX_LINE_BYTES) return false;
        std::string line(data + offset, end - offset);
        offset = end;
        if (offset < length && data[offset] == '\r') ++offset;
        if (offset < length && data[offset] == '\n') ++offset;
        Trim(line);
        if (line.empty() || !line.compare(0, 2, "//")) continue;
        const size_t split = line.find_first_of(" \t");
        const std::string token = Upper(line.substr(0, split));
        std::string value = split == std::string::npos ? "" : line.substr(split + 1);
        if (!Value(value)) return false;
        if (!version) {
            if (token != "VERSION" || value != "1") return false;
            version = true;
            continue;
        }
        if (awaitingBrace) {
            if (token != "{" || !value.empty()) return false;
            awaitingBrace = false;
            inEntry = true;
            reference.clear();
            for (int i = 0; i < 10; ++i) translations[i].clear();
            continue;
        }
        if (token == "}") {
            if (!inEntry || !value.empty()) return false;
            inEntry = false;
            ++count;
            if (!reference.empty()) {
                const int used = translations[selected].empty() ? 0 : selected;
                std::string text = translations[used];
                if (used == 0 || used == 1 || used == 2 || used == 7) FixWesternText(text);
                entries[Upper(reference)] = text;
            }
            continue;
        }
        if (token == "REFERENCE") {
            if (value.empty() || value.size() >= 256 ||
                value.find_first_of(" \t\r\n") != std::string::npos) return false;
            if (inEntry) reference = value;
            else package = Upper(value);
        }
        else if (inEntry) {
            if (!token.compare(0, 13, "TEXT_LANGUAGE")) {
                unsigned index;
                if (!Number(token.substr(13), 10, index) || !index) return false;
                translations[index - 1] = value;
            }
            else if (token != "FLAGS" && token != "NOTES") return false;
        }
        else if (token == "COUNT") {
            if (haveCount || !Number(value, 256, declared)) return false;
            haveCount = true;
        }
        else if (token == "INDEX") {
            unsigned index;
            if (!haveCount || count >= declared || !Number(value, 255, index) ||
                indices[index]) return false;
            indices[index] = true;
            awaitingBrace = true;
        }
        else if (token != "ID" && token != "DESCRIPTION" && token != "CONFIG" && token != "NOTES")
            return false;
    }
    if (!version || !haveCount || awaitingBrace || inEntry || package.empty() || count != declared)
        return false;
    for (Strings::const_iterator it = entries.begin(); it != entries.end(); ++it) {
        if (package.size() + 1 + it->first.size() >= 256) return false;
        if (!it->second.empty()) result[package + "_" + it->first] = it->second;
    }
    out.swap(result);
    return true;
}
}

#endif

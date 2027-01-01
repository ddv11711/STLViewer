#include "translations.h"
#include "resource.h"
#include <windows.h>
#include <algorithm>
#include <fstream>
#include <sstream>

namespace {
namespace fs = std::filesystem;

bool sameName(std::wstring_view a, std::wstring_view b)
{
    return CompareStringOrdinal(a.data(), int(a.size()), b.data(), int(b.size()), TRUE) == CSTR_EQUAL;
}

std::string_view trim(std::string_view value)
{
    const auto first = value.find_first_not_of(" \t\r");
    if (first == value.npos) return {};
    return value.substr(first, value.find_last_not_of(" \t\r") - first + 1);
}

auto parseDictionary(std::istream& input)
{
    std::map<std::string, std::wstring, std::less<>> result;
    std::string line;
    while (std::getline(input, line)) {
        auto text = trim(line);
        if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);
        const auto split = text.find('=');
        if (split == text.npos || text.starts_with(';') || text.starts_with('#') ||
            text.find('\0') != text.npos) continue;
        const auto key = trim(text.substr(0, split));
        const auto value = trim(text.substr(split + 1));
        if (key.empty() || value.empty()) continue;
        std::wstring decoded(value.size(), L'\0');
        const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
                                               int(value.size()), decoded.data(), int(decoded.size()));
        if (!length) continue;
        decoded.resize(length);
        result[std::string(key)] = std::move(decoded);
    }
    return result;
}

auto englishDictionary()
{
    const auto resource = FindResourceW(nullptr, MAKEINTRESOURCEW(ID_ENGLISH), RT_RCDATA);
    const auto handle = resource ? LoadResource(nullptr, resource) : nullptr;
    const auto data = handle ? static_cast<const char*>(LockResource(handle)) : nullptr;
    std::istringstream input(data ? std::string(data, SizeofResource(nullptr, resource)) : std::string{});
    return parseDictionary(input);
}
} // namespace

fs::path languageDirectory()
{
    std::wstring exe(32768, L'\0');
    const auto length = GetModuleFileNameW(nullptr, exe.data(), DWORD(exe.size()));
    if (!length || length >= exe.size()) return {};
    exe.resize(length);
    return fs::path(exe).parent_path() / L"Languages";
}

Languages::Languages(const fs::path& directory)
{
    entries.push_back({L"EN", englishDictionary()});
    if (directory.empty()) return;

    std::error_code ec;
    for (fs::directory_iterator it(directory, ec), end; !ec && it != end; it.increment(ec)) {
        const auto& file = it->path();
        if (!sameName(file.extension().native(), L".ini") || !it->is_regular_file(ec) ||
            it->file_size(ec) > 256 * 1024) continue;

        std::ifstream input(file, std::ios::binary);
        auto strings = parseDictionary(input);
        // Ignore unrelated INI files and let incomplete translations inherit from EN.
        std::erase_if(strings, [&](const auto& pair) { return !entries.front().strings.contains(pair.first); });
        if (strings.empty() || input.bad()) continue;
        auto name = file.stem().wstring();
        if (sameName(name, L"EN")) {
            entries.front().name = std::move(name);
            for (auto& [key, value] : strings) entries.front().strings[key] = std::move(value);
        } else {
            entries.push_back({std::move(name), std::move(strings)});
        }
    }
    std::sort(entries.begin() + 1, entries.end(), [](const Entry& a, const Entry& b) {
        return CompareStringOrdinal(a.name.c_str(), -1, b.name.c_str(), -1, TRUE) == CSTR_LESS_THAN;
    });
}

const wchar_t* Languages::operator[](const char* key) const
{
    const auto& strings = entries[active].strings;
    const auto it = strings.find(key);
    if (it != strings.end()) return it->second.c_str();
    const auto& english = entries.front().strings;
    const auto fallback = english.find(key);
    return fallback != english.end() ? fallback->second.c_str() : L"?";
}

int Languages::find(std::wstring_view name) const
{
    for (int i = 0; i < windowsOption(); ++i)
        if (sameName(entries[i].name, name)) return i;
    return -1;
}

const wchar_t* Languages::label(int index) const
{
    return index == windowsOption() ? (*this)["system"] : entries.at(index).name.c_str();
}

std::wstring Languages::preference() const
{
    // Asterisk is not a valid Windows filename, so it cannot collide with a dictionary.
    return choice == windowsOption() ? L"*" : name();
}

void Languages::restore(std::wstring_view preference)
{
    // Older versions saved "en", "ru", or "system".
    const int index = find(preference);
    if (index >= 0) select(index);
    else select(preference == L"*" || preference == L"system" ? windowsOption() : 0);
}

void Languages::select(int index)
{
    choice = (index >= 0 && index < count()) ? index : 0;
    if (choice == windowsOption()) refreshSystemLanguage();
    else active = choice;
}

bool Languages::refreshSystemLanguage()
{
    if (choice != windowsOption()) return false;
    wchar_t locale[LOCALE_NAME_MAX_LENGTH]{};
    LCIDToLocaleName(MAKELCID(GetUserDefaultUILanguage(), SORT_DEFAULT), locale, ARRAYSIZE(locale), 0);
    std::wstring_view tag(locale);
    int index = find(tag);
    if (index < 0) index = find(tag.substr(0, tag.find(L'-')));
    const int previous = active;
    active = std::max(0, index);
    return active != previous;
}

void Languages::setDialogLanguage() const
{
    wchar_t locale[LOCALE_NAME_MAX_LENGTH]{};
    const LCID id = ResolveLocaleName(name().c_str(), locale, ARRAYSIZE(locale))
                  ? LocaleNameToLCID(locale, 0) : 0;
    SetThreadUILanguage(id ? LANGIDFROMLCID(id) : MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US));
}

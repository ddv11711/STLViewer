#include "settings.h"
#include <shlobj.h>
#include <sstream>
#include <string>

namespace {
std::wstring readSetting(const std::filesystem::path& file, const wchar_t* key)
{
    if (file.empty()) return {};
    wchar_t value[1536]{};
    GetPrivateProfileStringW(L"Appearance", key, L"", value, ARRAYSIZE(value), file.c_str());
    return value;
}

bool writeSetting(const std::filesystem::path& file, const wchar_t* key, const wchar_t* value)
{
    if (file.empty()) return false;
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    if (error) return false;
    return WritePrivateProfileStringW(L"Appearance", key, value, file.c_str()) != FALSE;
}
} // namespace

std::filesystem::path settingsPath()
{
    PWSTR local = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DEFAULT, nullptr, &local)))
        return {};
    std::filesystem::path directory(local);
    CoTaskMemFree(local);
    return directory / L"STLViewer" / L"settings.ini";
}

ThemeMode readTheme(const std::filesystem::path& file)
{
    const auto value = readSetting(file, L"Theme");
    if (value == L"light") return ThemeMode::light;
    if (value == L"dark") return ThemeMode::dark;
    return ThemeMode::system;
}

bool writeTheme(const std::filesystem::path& file, ThemeMode mode)
{
    return writeSetting(file, L"Theme", mode == ThemeMode::light ? L"light" :
                        mode == ThemeMode::dark ? L"dark" : L"system");
}

std::wstring readLanguage(const std::filesystem::path& file)
{
    auto value = readSetting(file, L"Language");
    if (value.starts_with(L':')) {
        std::wistringstream input(value.substr(1));
        value.clear();
        unsigned code;
        while (input >> std::hex >> code && code > 0 && code <= 0xffff)
            value.push_back(static_cast<wchar_t>(code));
    }
    return value.empty() ? L"EN" : value;
}

bool writeLanguage(const std::filesystem::path& file, const std::wstring& preference)
{
    // Windows profile APIs save legacy INI files in the local ANSI code page.
    // Keep common tags readable and preserve arbitrary Unicode file names.
    if (preference.find_first_not_of(L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_*") ==
        std::wstring::npos)
        return writeSetting(file, L"Language", preference.c_str());

    std::wostringstream encoded;
    encoded << L':' << std::hex;
    for (wchar_t ch : preference) encoded << static_cast<unsigned>(ch) << L' ';
    return writeSetting(file, L"Language", encoded.str().c_str());
}

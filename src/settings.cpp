#include "settings.h"
#include <shlobj.h>
#include <string>

namespace {
std::wstring readSetting(const std::filesystem::path& file, const wchar_t* key)
{
    if (file.empty()) return {};
    wchar_t value[32]{};
    GetPrivateProfileStringW(L"Appearance", key, L"system", value, ARRAYSIZE(value), file.c_str());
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

Language readLanguage(const std::filesystem::path& file)
{
    const auto value = readSetting(file, L"Language");
    if (value == L"en") return Language::english;
    if (value == L"ru") return Language::russian;
    return Language::system;
}

bool writeLanguage(const std::filesystem::path& file, Language preference)
{
    return writeSetting(file, L"Language", preference == Language::english ? L"en" :
                        preference == Language::russian ? L"ru" : L"system");
}

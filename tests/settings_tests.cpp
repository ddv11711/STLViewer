#include "settings.h"
#include <iostream>

namespace {
void check(bool valid, const char* message)
{
    if (!valid) throw std::runtime_error(message);
}

void checkSettings(const std::filesystem::path& file)
{
    check(readLanguage(file) == Language::system, "First launch must follow Windows");
    check(writeTheme(file, ThemeMode::dark), "Could not save theme");
    check(readLanguage(file) == Language::system, "Older settings must follow Windows");
    for (auto language : {Language::english, Language::russian, Language::system}) {
        check(writeLanguage(file, language), "Could not save language");
        check(readLanguage(file) == language, "Language did not persist");
        check(readTheme(file) == ThemeMode::dark, "Changing language reset the theme");
    }
    check(writeLanguage(file, Language::english) && writeTheme(file, ThemeMode::light),
          "Could not save preferences");
    check(readLanguage(file) == Language::english, "Changing theme reset the language");
}
} // namespace

int main()
{
    wchar_t file[MAX_PATH]{};
    try {
        constexpr LANGID ru = 0x0419, en = 0x0409, de = 0x0407;
        check(resolveLanguage(Language::system, ru) == Language::russian, "Russian Windows");
        check(resolveLanguage(Language::system, en) == Language::english, "English Windows");
        check(resolveLanguage(Language::system, de) == Language::english, "Unsupported language");
        check(resolveLanguage(Language::system, 0) == Language::english, "Unknown language");
        check(resolveLanguage(Language::english, ru) == Language::english, "English override");
        check(resolveLanguage(Language::russian, en) == Language::russian, "Russian override");
        const auto dir = std::filesystem::temp_directory_path();
        check(GetTempFileNameW(dir.c_str(), L"stv", 0, file) != 0, "Could not create temporary file");
        checkSettings(file);
    } catch (const std::exception& e) {
        if (*file) DeleteFileW(file);
        std::cerr << e.what() << '\n';
        return 1;
    }
    return DeleteFileW(file) ? 0 : 1;
}

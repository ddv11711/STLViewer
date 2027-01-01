#include "settings.h"
#include "translations.h"
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
namespace fs = std::filesystem;

void check(bool valid, const char* message)
{
    if (!valid) throw std::runtime_error(message);
}

void checkSettings(const fs::path& file)
{
    check(readLanguage(file) == L"EN", "First launch must use English");
    check(writeTheme(file, ThemeMode::dark), "Could not save theme");
    check(readLanguage(file) == L"EN", "Older settings without a language must use English");
    for (auto language : {L"EN", L"RU", L"pt-BR", L"日本語", L"Українська мова", L"*"}) {
        check(writeLanguage(file, language), "Could not save language");
        check(readLanguage(file) == language, "Language did not persist");
        check(readTheme(file) == ThemeMode::dark, "Changing language reset the theme");
    }
    check(writeLanguage(file, L"ru") && writeTheme(file, ThemeMode::light), "Could not save preferences");
    check(readLanguage(file) == L"ru", "Changing theme reset the language");

    Languages installed;
    installed.restore(readLanguage(file));
    check(installed.name() == L"RU", "Could not restore a legacy Russian preference");
    check(installed["open"] == std::wstring_view(L"Открыть"), "Russian UI missing");
    check(std::wstring_view(installed["invalidObj"]).starts_with(L"Не удалось прочитать"),
          "Russian model error missing");
    check(installed["thumbnailTitle"] == std::wstring_view(L"Эскизы STL и OBJ в Проводнике"),
          "Russian thumbnail utility translation missing");
    installed.restore(L"system");
    check(installed.selected() == installed.count()-1, "Legacy Windows preference");
    installed.restore(L"en");
    check(installed.name() == L"EN" && installed.selected() == 0, "Legacy English preference");
}

void checkDictionaries(const fs::path& folder)
{
    Languages standalone(folder);
    check(standalone.name() == L"EN" && standalone["open"] == std::wstring_view(L"Open"),
          "Missing English fallback without a Languages directory");

    fs::create_directory(folder);
    std::ofstream(folder / "EN.ini") << "[Strings]\nopen=Open here\n";
    std::ofstream(folder / "DE.ini") << "\xEF\xBB\xBF[Strings]\n; comment\nopen = Öffnen\nfit=\nhome=A=B\n";
    std::ofstream(folder / L"日本語.INI") << "open=開く\n";
    std::ofstream(folder / "bad.ini") << "unrelated=123\nopen=\xFF\n";
    std::ofstream(folder / "missing.txt") << "fit=Not a dictionary\n";
    fs::create_directory(folder / "fake.ini");

    Languages languages(folder);
    check(languages.count() == 4, "Expected EN, DE, Japanese and Windows default");
    check(languages["open"] == std::wstring_view(L"Open here"), "External EN override missing");
    check(languages.label(1) == std::wstring_view(L"DE"), "Option label must be the file stem");
    languages.restore(L"de");
    check(languages.name() == L"DE" && languages["open"] == std::wstring_view(L"Öffnen"),
          "Case-insensitive language selection or UTF-8 failed");
    check(languages["fit"] == std::wstring_view(L"Fit view"), "Blank translation must fall back");
    check(languages["home"] == std::wstring_view(L"A=B"), "Text after the first '=' was lost");
    languages.select(2);
    check(languages.preference() == L"日本語" && languages["open"] == std::wstring_view(L"開く"),
          "Unicode dictionary name or translation failed");

    fs::remove(folder / "DE.ini");
    Languages restarted(folder);
    restarted.restore(L"DE");
    check(restarted.name() == L"EN", "Deleted selection must fall back to English");
}
} // namespace

int main()
{
    const auto temp = fs::temp_directory_path() / (L"STLViewer-tests-" + std::to_wstring(GetCurrentProcessId()));
    if (!fs::create_directory(temp)) return 1;
    int result = 0;
    try {
        checkSettings(temp / L"settings.ini");
        checkDictionaries(temp / L"Languages");
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        result = 1;
    }
    fs::remove_all(temp);
    return result;
}

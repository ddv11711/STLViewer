#pragma once
#include "language.h"

namespace strings {
inline constexpr Translation open{L"Open", L"Открыть"};
inline constexpr Translation fit{L"Fit view", L"Вписать"};
inline constexpr Translation home{L"Reset view", L"Исходный вид"};
inline constexpr Translation theme{L"Theme", L"Тема"};
inline constexpr Translation system{L"Windows default", L"Как в Windows"};
inline constexpr Translation light{L"Light", L"Светлая"};
inline constexpr Translation dark{L"Dark", L"Тёмная"};
inline constexpr Translation language{L"Language", L"Язык"};
inline constexpr Translation recent{L"Recent files", L"Последние файлы"};
inline constexpr Translation empty{L"No recent files", L"Вы ещё не открывали файлы"};
inline constexpr Translation clear{L"Clear", L"Очистить"};
inline constexpr Translation triangles{L"Triangles", L"Треугольники"};
inline constexpr Translation controls{
    L"Left drag – rotate       Wheel – zoom       Middle drag – pan",
    L"ЛКМ – вращение       Колесо – масштаб       СКМ – сдвиг"};
inline constexpr Translation rotate{L"Left drag – rotate", L"ЛКМ – вращение"};
inline constexpr Translation openModel{L"Open model", L"Открыть деталь"};
inline constexpr Translation modelFilter{
    L"3D models (*.stl, *.obj)\0*.stl;*.obj\0STL (*.stl)\0*.stl\0Wavefront OBJ (*.obj)\0*.obj\0",
    L"3D-модели (*.stl, *.obj)\0*.stl;*.obj\0STL (*.stl)\0*.stl\0Wavefront OBJ (*.obj)\0*.obj\0"};
inline constexpr Translation missingFile{
    L"File not found. It was removed from the recent files list.",
    L"Файл не найден. Он удалён из списка недавних файлов."};
inline constexpr Translation themeNotSaved{
    L"The theme changed, but could not be saved for the next launch.",
    L"Тема изменена, но сохранить её для следующего запуска не удалось."};
inline constexpr Translation languageNotSaved{
    L"The language changed, but could not be saved for the next launch.",
    L"Язык изменён, но сохранить его для следующего запуска не удалось."};
inline constexpr Translation errorTitle{L"STL Viewer error", L"Ошибка STL Viewer"};

inline constexpr Translation thumbnailTitle{
    L"STL and OBJ thumbnails in File Explorer", L"Эскизы STL и OBJ в Проводнике"};
inline constexpr Translation disableThumbnails{
    L"STL and OBJ thumbnails are enabled. Disable them for the current user?",
    L"Эскизы STL и OBJ включены. Отключить их для текущего пользователя?"};
inline constexpr Translation enableThumbnails{
    L"Show thumbnails for STL and OBJ files? Your default apps will stay the same.",
    L"Показывать на значках файлов STL и OBJ изображения деталей? Программа для открытия файлов останется прежней."};
inline constexpr Translation thumbnailsEnabled{
    L"Thumbnails are enabled. Choose View → Large icons in File Explorer.",
    L"Эскизы включены. В Проводнике выберите «Вид» → «Крупные значки»."};
inline constexpr Translation thumbnailsDisabled{
    L"Thumbnails are disabled. Windows may temporarily display cached images.",
    L"Построение эскизов отключено. Windows может временно показывать сохранённые изображения."};
inline constexpr Translation thumbnailConflict{
    L"Another thumbnail provider is already registered for one or both formats. Its settings were preserved.",
    L"Для одного или обоих форматов уже назначен другой обработчик. Его настройки сохранены."};
inline constexpr Translation missingDll{
    L"Place STLThumbnail.dll in the same folder as this program.",
    L"Поместите STLThumbnail.dll рядом с этой программой."};
inline constexpr Translation thumbnailError{
    L"Could not change the setting. Check file permissions and try again.",
    L"Не удалось изменить настройку. Проверьте доступ к файлам и повторите попытку."};
} // namespace strings

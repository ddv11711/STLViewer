#include "recent.h"
#include <windows.h>
#include <algorithm>
#include <fstream>
#include <string>

namespace {
namespace fs = std::filesystem;

bool samePath(const fs::path& a, const fs::path& b)
{
    return CompareStringOrdinal(a.c_str(),-1,b.c_str(),-1,TRUE)==CSTR_EQUAL;
}
} // namespace

void RecentFiles::initialize(const Path& settings)
{
    storage=settings.empty() ? Path{} : settings.parent_path()/L"recent.txt";
    paths.clear();
    reload();
}

void RecentFiles::reload()
{
    if (storage.empty()) return;
    std::error_code ec;
    if (fs::file_size(storage,ec)>1024*1024 || ec) return;
    std::ifstream input(storage,std::ios::binary);
    if (!input) return;
    std::vector<Path> files;
    std::string line;
    while (files.size()<limit && std::getline(input,line)) {
        if (!line.empty() && line.back()=='\r') line.pop_back();
        if (line.empty() || line.find('\0')!=std::string::npos) continue;
        try {
            Path file(std::u8string(line.begin(),line.end()));
            if (!file.is_absolute() || !file.has_filename()) continue;
            if (std::none_of(files.begin(),files.end(),[&](const auto& p){return samePath(p,file);}))
                files.push_back(std::move(file));
        } catch (const std::exception&) {
            // A damaged history entry must not prevent the viewer from starting.
        }
    }
    if (!input.bad()) paths=std::move(files);
}

void RecentFiles::save() const
{
    if (storage.empty()) return;
    std::error_code ec;
    fs::create_directories(storage.parent_path(),ec);
    if (ec) return;
    // Keep an intact list on disk if another instance opens a model while we write.
    Path temporary=storage;
    temporary+=L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
    std::ofstream output(temporary,std::ios::binary|std::ios::trunc);
    if (!output) return;
    for (const auto& path : paths) {
        const auto bytes=path.u8string();
        output.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        output.put('\n');
    }
    output.close();
    if (!output || !MoveFileExW(temporary.c_str(),storage.c_str(),MOVEFILE_REPLACE_EXISTING))
        fs::remove(temporary,ec);
}

void RecentFiles::remember(const Path& file)
{
    std::error_code ec;
    const Path absolute=fs::absolute(file,ec).lexically_normal();
    if (ec || absolute.empty()) return;
    reload();
    std::erase_if(paths,[&](const auto& p){return samePath(p,absolute);});
    paths.insert(paths.begin(),absolute);
    if (size()>limit) paths.pop_back();
    save();
}

void RecentFiles::forget(const Path& file)
{
    reload();
    std::erase_if(paths,[&](const auto& p){return samePath(p,file);});
    save();
}

void RecentFiles::clear()
{
    paths.clear();
    save();
}

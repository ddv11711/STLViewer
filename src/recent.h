#pragma once
#include <filesystem>
#include <vector>

class RecentFiles {
    using Path = std::filesystem::path;
    Path storage;
    std::vector<Path> paths;
    void save() const;

public:
    static constexpr int limit = 10;

    void initialize(const Path& settings);
    void reload();
    void remember(const Path& file);
    void forget(const Path& file);
    void clear();
    int size() const { return static_cast<int>(paths.size()); }
    const Path& operator[](int index) const { return paths.at(index); }
};

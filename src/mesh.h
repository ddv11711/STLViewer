#pragma once
#include <DirectXMath.h>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

// Three positions per triangle. The viewer normalizes a complete mesh, while
// the thumbnail provider can also work with batches in the file's coordinates.
struct Mesh {
    std::vector<DirectX::XMFLOAT3> vertices;
    void addTriangle(DirectX::XMFLOAT3 a, DirectX::XMFLOAT3 b, DirectX::XMFLOAT3 c);
    void normalize();
};

inline constexpr std::size_t maxModelBytes = 256ull * 1024 * 1024;
namespace binaryStl {
inline constexpr std::size_t headerBytes = 84;
inline constexpr std::size_t recordBytes = 50;

// Only trust the triangle count if it accounts for the complete file.
std::uint32_t triangleCount(std::span<const std::uint8_t> header, std::uint64_t fileSize);
void appendTriangles(Mesh& mesh, std::span<const std::uint8_t> records);
}

Mesh parseStl(std::span<const std::uint8_t> bytes);
Mesh parseObj(std::span<const std::uint8_t> bytes,
              std::chrono::steady_clock::time_point deadline = std::chrono::steady_clock::time_point::max());
Mesh readModel(const std::filesystem::path& path);


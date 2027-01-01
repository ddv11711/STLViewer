#include "mesh.h"
#include "language.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>
#include <cwchar>
#include <fstream>
#include <stdexcept>
#include <string_view>

namespace {
using Point = DirectX::XMFLOAT3;
using Bytes = std::span<const std::uint8_t>;

[[noreturn]] void malformed()
{
    throw ViewerError("Could not read the STL geometry. Check the file format and make sure the file is complete.",
                      "Не удалось прочитать геометрию STL. Проверьте формат и целостность файла.");
}

template<class T>
T readValue(const std::uint8_t* src)
{
    T result;
    std::memcpy(&result, src, sizeof(T));
    return result;
}

} // namespace

void Mesh::addTriangle(Point a, Point b, Point c)
{
    for (auto v : {a, b, c}) {
        if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z)) {
            throw ViewerError("Vertex coordinates must be finite numbers.",
                              "Координаты вершин должны быть конечными числами.");
        }
    }
    const double ux = double(b.x) - a.x, uy = double(b.y) - a.y, uz = double(b.z) - a.z;
    const double vx = double(c.x) - a.x, vy = double(c.y) - a.y, vz = double(c.z) - a.z;
    if (uy * vz == uz * vy && uz * vx == ux * vz && ux * vy == uy * vx) {
        return; // A facet with zero area contributes nothing to the image.
    }
    vertices.insert(vertices.end(), {a, b, c});
}

namespace {
class Tokens {
    std::string_view text;
public:
    explicit Tokens(Bytes bytes)
        : text(reinterpret_cast<const char*>(bytes.data()), bytes.size())
    {
        if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);
    }

    std::string_view next()
    {
        constexpr std::string_view whitespace = " \t\r\n\f\v";
        const auto first = text.find_first_not_of(whitespace);
        if (first == text.npos) return {};
        text.remove_prefix(first);
        const auto n = std::min(text.find_first_of(whitespace), text.size());
        const auto word = text.substr(0, n);
        text.remove_prefix(n);
        return word;
    }

    void skipLine()
    {
        text.remove_prefix(std::min(text.find_first_of("\r\n"), text.size()));
    }

    void expect(std::string_view word)
    {
        if (next() != word) malformed();
    }

    float number()
    {
        auto word = next();
        if (word.starts_with('+')) word.remove_prefix(1);
        if (word.empty()) malformed();
        float value{};
        const auto end = word.data() + word.size();
        const auto result = std::from_chars(word.data(), end, value);
        if (result.ec != std::errc{} || result.ptr != end) malformed();
        return value;
    }

    Point point() { return {number(), number(), number()}; }
};

Mesh ascii(Bytes bytes)
{
    Tokens t(bytes);
    Mesh mesh;
    for (auto start = t.next(); !start.empty(); start = t.next()) {
        if (start != "solid") malformed();
        t.skipLine();
        for (;;) {
            const auto token = t.next();
            if (token == "endsolid") {
                t.skipLine();
                break;
            }
            if (token != "facet") malformed();
            t.expect("normal");
            t.point();
            t.expect("outer");
            t.expect("loop");
            Point p[3];
            for (auto& v : p) {
                t.expect("vertex");
                v = t.point();
            }
            t.expect("endloop");
            t.expect("endfacet");
            mesh.addTriangle(p[0], p[1], p[2]);
        }
    }
    return mesh;
}

} // namespace

void Mesh::normalize()
{
    if (vertices.empty()) {
        throw ViewerError("The file contains no triangles with a nonzero area.",
                          "В файле нет треугольников с ненулевой площадью.");
    }
    Point lo = vertices.front(), hi = lo;
    for (const auto& v : vertices) {
        lo.x = std::min(lo.x, v.x); hi.x = std::max(hi.x, v.x);
        lo.y = std::min(lo.y, v.y); hi.y = std::max(hi.y, v.y);
        lo.z = std::min(lo.z, v.z); hi.z = std::max(hi.z, v.z);
    }
    const double cx = (double(lo.x) + hi.x) / 2;
    const double cy = (double(lo.y) + hi.y) / 2;
    const double cz = (double(lo.z) + hi.z) / 2;
    double radius2 = 0;
    for (const auto& v : vertices) {
        const double x = v.x - cx, y = v.y - cy, z = v.z - cz;
        radius2 = std::max(radius2, x*x + y*y + z*z);
    }
    if (!(radius2 > 0)) throw ViewerError("Could not determine the size of the model.",
                                          "Не удалось определить размеры модели.");
    const double s = 1.0 / std::sqrt(radius2);
    for (auto& v : vertices) {
        v = {float((v.x - cx) * s), float((v.y - cy) * s), float((v.z - cz) * s)};
    }
}

std::uint32_t binaryStl::triangleCount(Bytes header, std::uint64_t fileSize)
{
    if (header.size()<headerBytes) return 0;
    const auto n=readValue<std::uint32_t>(header.data()+80);
    return headerBytes+std::uint64_t(n)*recordBytes==fileSize ? n : 0;
}

void binaryStl::appendTriangles(Mesh& mesh, Bytes records)
{
    static_assert(sizeof(Point)==12);
    if (records.size()%recordBytes) malformed();
    mesh.vertices.reserve(mesh.vertices.size() + 3*(records.size()/recordBytes));
    for (std::size_t i=0; i<records.size(); i+=recordBytes) {
        const auto* p=records.data()+i;
        // The stored normal is optional in practice. The renderer derives it from the face.
        mesh.addTriangle(readValue<Point>(p + 12), readValue<Point>(p + 24),
                         readValue<Point>(p + 36));
    }
}

Mesh parseStl(Bytes bytes)
{
    if (bytes.empty()) malformed();
    if (bytes.size() > maxModelBytes)
        throw ViewerError("STL files must be 256 MiB or smaller.",
                          "Поддерживаются STL-файлы размером до 256 МиБ.");
    // A binary STL header can also start with "solid". Check the declared length first.
    Mesh mesh;
    if (binaryStl::triangleCount(bytes,bytes.size()))
        binaryStl::appendTriangles(mesh,bytes.subspan(binaryStl::headerBytes));
    else
        mesh=ascii(bytes);
    mesh.normalize();
    return mesh;
}

Mesh readModel(const std::filesystem::path& path)
{
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) throw ViewerError("Cannot open this file. Check the path and read permissions.",
                                 "Файл недоступен. Проверьте путь и права на чтение.");
    const std::streamoff length = file.tellg();
    if (length <= 0) throw ViewerError("The file is empty or unavailable.",
                                       "Файл пуст или недоступен.");
    if (length > static_cast<std::streamoff>(maxModelBytes))
        throw ViewerError("Models must be 256 MiB or smaller.",
                          "Поддерживаются модели размером до 256 МиБ.");
    std::vector<std::uint8_t> data(static_cast<std::size_t>(length));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(data.data()), length))
        throw ViewerError("Could not read the entire file.",
                          "Не удалось полностью прочитать файл.");
    return _wcsicmp(path.extension().c_str(), L".obj") == 0 ? parseObj(data) : parseStl(data);
}


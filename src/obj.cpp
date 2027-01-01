#include "mesh.h"
#include "language.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
using Point = DirectX::XMFLOAT3;
using Text = std::string_view;
using Clock = std::chrono::steady_clock;

[[noreturn]] void malformed()
{
    throw ViewerError("Could not read the Wavefront OBJ geometry. Check the vertices and faces.",
                      "Не удалось прочитать геометрию Wavefront OBJ. Проверьте вершины и грани.");
}

[[noreturn]] void tooComplex()
{
    throw ViewerError("This OBJ model is too complex to display.",
                      "Модель OBJ слишком сложна для просмотра.");
}

Text word(Text& line)
{
    constexpr Text space = " \t\f\v";
    const auto start = line.find_first_not_of(space);
    if (start == Text::npos) return {};
    line.remove_prefix(start);
    const auto token = line.substr(0, line.find_first_of(space));
    line.remove_prefix(token.size());
    return token;
}

template<class T>
T number(Text token)
{
    if (token.starts_with('+')) {
        token.remove_prefix(1);
        if (token.starts_with('-')) malformed();
    }
    if (token.empty()) malformed();
    T value{};
    const auto end = token.data() + token.size();
    const auto result = std::from_chars(token.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end || !std::isfinite(value)) malformed();
    return value;
}

Point corner(Text token, const std::vector<Point>& points)
{
    // All four forms (v, v/vt, v//vn, v/vt/vn) share the same position index.
    const auto slash = token.find('/');
    const auto index = number<int>(token.substr(0, slash));
    if (slash != Text::npos) {
        token.remove_prefix(slash + 1);
        const auto next = token.find('/');
        if (next != 0 && !number<int>(token.substr(0, next))) malformed();
        if (next != Text::npos && !number<int>(token.substr(next + 1))) malformed();
    }
    const auto offset = index < 0 ? std::int64_t(points.size()) + index : std::int64_t(index) - 1;
    if (offset < 0 || std::size_t(offset) >= points.size()) malformed();
    return points[std::size_t(offset)];
}

bool equal(Point a, Point b)
{
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

struct Vector { double x, y, z; };

Vector cross(Point a, Point b, Point c)
{
    const double ux = double(b.x)-a.x, uy = double(b.y)-a.y, uz = double(b.z)-a.z;
    const double vx = double(c.x)-a.x, vy = double(c.y)-a.y, vz = double(c.z)-a.z;
    return {uy*vz-uz*vy, uz*vx-ux*vz, ux*vy-uy*vx};
}

void triangulate(Mesh& mesh, std::vector<Point>& face, std::size_t& work)
{
    if (face.size() == 3) {
        mesh.addTriangle(face[0], face[1], face[2]);
        return;
    }
    // Project onto the plane perpendicular to the largest normal component.
    // Preserve the original winding even for a vertical or clockwise polygon.
    Vector normal{};
    for (std::size_t i = 2; i < face.size(); ++i) {
        const auto v = cross(face[0], face[i-1], face[i]);
        normal.x += v.x; normal.y += v.y; normal.z += v.z;
    }
    auto axis = &Vector::x;
    if (std::abs(normal.y) > std::abs(normal.*axis)) axis = &Vector::y;
    if (std::abs(normal.z) > std::abs(normal.*axis)) axis = &Vector::z;
    if (normal.*axis == 0) return;
    const auto turn = [&](Point a, Point b, Point c) {
        const auto area = cross(a, b, c).*axis;
        return normal.*axis > 0 ? area : -area;
    };

    bool convex = true;
    const auto n = face.size();
    for (std::size_t i = 0; i < n; ++i) {
        if (turn(face[(i+n-1)%n], face[i], face[(i+1)%n]) < 0) {
            convex = false;
            break;
        }
    }
    if (convex) {
        for (std::size_t i = 2; i < n; ++i)
            mesh.addTriangle(face[0], face[i-1], face[i]);
        return;
    }

    // Clip ears of concave faces. Bound the total search work for untrusted files.
    while (face.size() > 3) {
        const auto count = face.size();
        bool clipped = false;
        for (std::size_t i = 0; i < count; ++i) {
            const auto prev = (i+count-1)%count, next = (i+1)%count;
            const auto a = face[prev], b = face[i], c = face[next];
            if (turn(a,b,c) <= 0) continue;
            if (work < count) tooComplex();
            work -= count;
            bool clear = true;
            for (std::size_t j = 0; j < count; ++j) {
                if (j == prev || j == i || j == next) continue;
                const auto p = face[j];
                if (turn(a,b,p) >= 0 && turn(b,c,p) >= 0 && turn(c,a,p) >= 0) {
                    clear = false;
                    break;
                }
            }
            if (!clear) continue;
            mesh.addTriangle(a,b,c);
            face.erase(face.begin() + i);
            clipped = true;
            break;
        }
        if (!clipped) malformed();
    }
    mesh.addTriangle(face[0], face[1], face[2]);
}
} // namespace

Mesh parseObj(std::span<const std::uint8_t> bytes, Clock::time_point deadline)
{
    if (bytes.empty()) malformed();
    if (bytes.size() > maxModelBytes)
        throw ViewerError("Models must be 256 MiB or smaller.",
                          "Поддерживаются модели размером до 256 МиБ.");
    Text text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    if (text.find('\0') != Text::npos)
        throw ViewerError("Expected a Wavefront OBJ text file. This file contains binary data.",
                          "Ожидается текстовая 3D-модель Wavefront OBJ. Этот файл содержит двоичные данные.");
    if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);

    Mesh mesh;
    std::vector<Point> points, face;
    std::string continued;
    std::size_t work = 32'000'000;
    std::size_t lines = 0;
    while (!text.empty()) {
        if ((lines++ % 1024) == 0 && Clock::now() >= deadline) tooComplex();
        auto line = text.substr(0, text.find_first_of("\r\n"));
        text.remove_prefix(line.size());
        if (text.starts_with('\r')) text.remove_prefix(1);
        if (text.starts_with('\n')) text.remove_prefix(1);
        line = line.substr(0, line.find('#'));
        line = line.substr(0, line.find_last_not_of(" \t") + 1);
        if (line.ends_with('\\')) {
            if (continued.size() + line.size() > 1024 * 1024) tooComplex();
            continued.append(line.substr(0, line.size() - 1));
            continued.push_back(' ');
            continue;
        }
        if (!continued.empty()) {
            continued.append(line);
            line = continued;
        }
        // Groups share the position table. Never follow material or texture paths.
        const auto type = word(line);
        if (type == "v") {
            if (points.size() >= 6'000'000) tooComplex();
            // Rotate the usual Y-up OBJ coordinates into the viewer's Z-up frame.
            const auto x = number<float>(word(line));
            const auto y = number<float>(word(line));
            const auto z = number<float>(word(line));
            points.push_back({x, -z, y});
        } else if (type == "f") {
            face.clear();
            std::size_t corners = 0;
            for (auto token = word(line); !token.empty(); token = word(line)) {
                if (++corners > 8192) tooComplex();
                const auto v = corner(token, points);
                if (face.empty() || !equal(face.back(), v)) face.push_back(v);
            }
            if (corners < 3) malformed();
            if (equal(face.front(), face.back())) face.pop_back();
            if (face.size() >= 3) {
                if (mesh.vertices.size()/3 + face.size()-2 > 5'000'000) tooComplex();
                triangulate(mesh, face, work);
            }
        }
        continued.clear();
    }
    if (!continued.empty()) malformed();
    if (mesh.vertices.empty())
        throw ViewerError("The OBJ contains no faces with a nonzero area. Open a polygon mesh.",
                          "В OBJ нет граней с ненулевой площадью. Нужна полигональная 3D-модель.");
    mesh.normalize();
    return mesh;
}

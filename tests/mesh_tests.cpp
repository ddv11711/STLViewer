#include "mesh.h"

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
std::span<const std::uint8_t> bytes(std::string_view text)
{
    return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}

void check(bool valid, const char* message)
{
    if (!valid) throw std::runtime_error(message);
}

void expectInvalid(std::string_view text)
{
    try {
        parseObj(bytes(text));
    } catch (const std::runtime_error&) {
        return;
    }
    throw std::runtime_error("Invalid OBJ accepted");
}

void checkConcave(const char* face, int winding)
{
    const std::string points = "v 0 0 0\nv 2 0 0\nv 2 2 0\nv 1 .5 0\nv 0 2 0\n";
    const auto mesh = parseObj(bytes(points + face));
    check(mesh.vertices.size() == 9, "Concave pentagon should have three triangles");
    double area = 0;
    for (std::size_t i = 0; i < mesh.vertices.size(); i += 3) {
        const auto a = mesh.vertices[i], b = mesh.vertices[i+1], c = mesh.vertices[i+2];
        const auto cross = (b.x-a.x)*(c.z-a.z) - (b.z-a.z)*(c.x-a.x);
        check(cross*winding > 0, "Inconsistent winding or triangle outside polygon");
        area += cross * 0.5;
    }
    // The original area is 2.5 and normalization divides lengths by sqrt(2).
    check(std::abs(area - winding*1.25) < 1e-5, "Incorrect triangulated area");
}

void run()
{
    const auto mesh = parseObj(bytes(
        "\xEF\xBB\xBF# OBJ\r\nmtllib absent.mtl\r\n"
        "v 0 0 0\nv +1e0 0 0\nv 1 1 0\nv 0 1 0\n"
        "vt .5 .5\nvn 0 0 1\ng first\nusemtl ignored\n"
        "f 1/1/1 2/1/1 \\\r\n 3/1/1 4/1/1 # quad\n"
        "o second\nf -4//1 -3//1 -2//1\nf 1/1 2/1 3/1\n"
        "f 1 1 2 3 1"));
    check(mesh.vertices.size() == 15, "Face syntax, continuation or group handling");
    check(mesh.vertices[0].z < mesh.vertices[2].z, "Y-up conversion");
    checkConcave("f 1 2 3 4 5", 1);
    checkConcave("f -1 -2 -3 -4 -5", -1);

    const std::string triangle = "v 0 0 0\nv 1 0 0\nv 0 0 1\n";
    for (const auto* face : {"", "f 1 2", "f 0 2 3", "f 1 2 4", "f -4 2 3",
                             "f 1 2 3/", "f 1 2//x 3", "f 1 2 2", "f 1 2 -2147483648"})
        expectInvalid(triangle + face);
    expectInvalid(triangle + "v nan 0 0\nf 1 2 3");
    expectInvalid(triangle + "f 1 2 3\n" + '\0');

    const auto stl = parseStl(bytes("solid test\nfacet normal 0 0 1\nouter loop\n"
        "vertex 0 0 0\nvertex 1 0 0\nvertex 0 1 0\nendloop\nendfacet\nendsolid test"));
    check(stl.vertices.size() == 3 && stl.vertices[0].y < stl.vertices[2].y, "STL regression");
}
} // namespace

int main()
{
    try {
        run();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}

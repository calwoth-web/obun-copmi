#include "../src/core.hpp"
#include <cstdio>
#include <sstream>
static int failed = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failed; } } while (0)
int main() {
    using namespace rr;
    double x, y;
    CHECK(project({}, {}, 90, 800, 600, x, y) && std::abs(x - 400) < 1e-6 && std::abs(y - 300) < 1e-6);
    CHECK(project({}, {45, 0}, 90, 800, 600, x, y) && std::abs(x - 800) < 1e-6);
    CHECK(!project({}, {180, 0}, 90, 800, 600, x, y));
    CHECK(project({0, 20}, {0, 20}, 90, 800, 600, x, y) && std::abs(y - 300) < 1e-6);
    Angles a; aim(a, {1, 0}, {3, 0}, 0, 6, .016); CHECK(std::abs(a.yaw - 1) < 1e-9);       // off: raw input
    Angles b; aim(b, {}, {3, 0}, 100, 6, .016);   CHECK(b.yaw > 0 && b.yaw <= .321);       // capped pull
    Angles c; aim(c, {}, {30, 0}, 100, 6, .016);  CHECK(c.yaw == 0);                       // out of radius
    Angles d; aim(d, {}, {.1, 0}, 100, 6, 1);     CHECK(std::abs(d.yaw - .1) < 1e-9);      // no overshoot
    Settings s; std::istringstream in("fov=500\r\ngap=abc\nsize=12\nkey_menu=F8\n"); s.load(in);
    CHECK(s[Fov] == 120 && s[Gap] == 4 && s[Size] == 12 && s.keys["key_menu"] == "F8");
    std::stringstream io; s.save(io); Settings t; t.load(io);
    CHECK(t[Size] == 12 && t.keys["key_menu"] == "F8" && t.windowTitle == "ROB RUN");
    std::printf(failed ? "%d failed\n" : "All tests passed\n", failed);
    return failed != 0;
}

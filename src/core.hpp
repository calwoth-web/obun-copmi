// Portable logic: settings, projection, practice-only aim assist. No Windows code.
#pragma once
#include <algorithm>
#include <cmath>
#include <istream>
#include <map>
#include <ostream>
#include <string>

namespace rr {
constexpr double kPi = 3.14159265358979323846;

struct Item { const char* key; const char* label; int value, lo, hi, step; };
enum Id { Overlay, Size, Gap, Thick, Dot, Color, Fov, Sens, Assist, AssistRadius, Speed, Count };

struct Settings {
    Item item[Count] = {
        {"overlay", "Overlay (read warning)", 0, 0, 1, 1},
        {"size", "Crosshair length", 8, 0, 40, 1},
        {"gap", "Crosshair gap", 4, 0, 30, 1},
        {"thickness", "Thickness", 2, 1, 8, 1},
        {"dot", "Centre dot", 1, 0, 1, 1},
        {"color", "Colour (0-5)", 0, 0, 5, 1},
        {"fov", "Practice FOV (deg)", 90, 60, 120, 5},
        {"sensitivity", "Practice sensitivity", 10, 1, 50, 1},
        {"assist", "Practice assist %", 0, 0, 100, 10},
        {"assist_radius", "Assist radius (deg)", 6, 1, 20, 1},
        {"target_speed", "Target speed (deg/s)", 30, 5, 90, 5},
    };
    // Hotkeys as text, e.g. "Ctrl+Alt+M".
    std::map<std::string, std::string> keys{
        {"key_menu", "Ctrl+Alt+M"}, {"key_overlay", "Ctrl+Alt+X"}, {"key_practice", "Ctrl+Alt+P"}};
    std::string windowTitle = "ROB RUN";

    int operator[](Id i) const { return item[i].value; }
    void set(int i, int v) { item[i].value = std::clamp(v, item[i].lo, item[i].hi); }

    void load(std::istream& in) {
        for (std::string line; std::getline(in, line);) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            auto eq = line.find('=');
            if (eq == std::string::npos) continue;
            auto k = line.substr(0, eq), v = line.substr(eq + 1);
            if (keys.count(k)) keys[k] = v;
            else if (k == "window_title") windowTitle = v;
            else for (int i = 0; i < Count; ++i)
                if (k == item[i].key) try { set(i, std::stoi(v)); } catch (...) {}
        }
    }
    void save(std::ostream& out) const {
        for (auto& i : item) out << i.key << '=' << i.value << '\n';
        for (auto& [k, v] : keys) out << k << '=' << v << '\n';
        out << "window_title=" << windowTitle << '\n';
    }
};

struct Angles { double yaw = 0, pitch = 0; }; // degrees; +yaw right, +pitch up

inline double wrap(double d) { return std::remainder(d, 360.0); }

// Perspective projection of a direction into a w*h view. False if behind the camera.
inline bool project(Angles cam, Angles t, double hfov, int w, int h, double& x, double& y) {
    const double r = kPi / 180, yaw = wrap(t.yaw - cam.yaw) * r, p = t.pitch * r, c = cam.pitch * r;
    const double dx = std::cos(p) * std::sin(yaw), wy = std::sin(p), wz = std::cos(p) * std::cos(yaw);
    const double dy = wy * std::cos(c) - wz * std::sin(c), dz = wz * std::cos(c) + wy * std::sin(c);
    if (dz <= 0.01) return false;
    const double f = (w / 2.0) / std::tan(hfov * r / 2);
    x = w / 2.0 + f * dx / dz;
    y = h / 2.0 - f * dy / dz;
    return true;
}

inline double errorDeg(Angles a, Angles b) { return std::hypot(wrap(b.yaw - a.yaw), b.pitch - a.pitch); }

// Moves the SIMULATED camera: slowdown near the target plus a capped pull toward it.
inline void aim(Angles& cam, Angles move, Angles target, int strength, double radius, double dt) {
    const double s = strength / 100.0, before = errorDeg(cam, target);
    const double closeness = std::max(0.0, 1 - before / radius);
    const double scale = 1 - 0.6 * s * closeness;
    cam.yaw += move.yaw * scale;
    cam.pitch += move.pitch * scale;
    const double err = errorDeg(cam, target);
    if (s > 0 && err > 1e-9 && err < radius) {
        const double k = std::min(1.0, s * 20 * dt / err); // at most 20 deg/s
        cam.yaw += wrap(target.yaw - cam.yaw) * k;
        cam.pitch += (target.pitch - cam.pitch) * k;
    }
    cam.pitch = std::clamp(cam.pitch, -85.0, 85.0);
}

// Smooth repeating path for the practice target.
inline Angles path(double phase) { return {35 * std::sin(phase), 12 * std::sin(phase * 1.7)}; }
}

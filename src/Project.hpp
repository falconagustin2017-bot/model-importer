#pragma once

#include <Geode/Geode.hpp>
#include "Model.hpp"

using namespace geode::prelude;

struct Seg {
    CCPoint a, b;
};

// Rotates the model by the given angle (degrees, X then Y then Z), projects it in
// perspective and returns every edge as a 2D segment. R is the radius (in game units)
// that the model fits into. Coordinates are centered on (0, 0).
inline std::vector<Seg> projectSegments(Model const& m, Vec3 angleDeg, float R) {
    constexpr float kPi = 3.14159265358979f;
    float ax = angleDeg.x * kPi / 180.f, ay = angleDeg.y * kPi / 180.f, az = angleDeg.z * kPi / 180.f;
    float sx = std::sin(ax), cx = std::cos(ax);
    float sy = std::sin(ay), cy = std::cos(ay);
    float sz = std::sin(az), cz = std::cos(az);

    auto rotate = [&](Vec3 p) {
        float y = p.y * cx - p.z * sx;
        float z = p.y * sx + p.z * cx;
        p.y = y; p.z = z;
        float x = p.x * cy + p.z * sy;
        z = -p.x * sy + p.z * cy;
        p.x = x; p.z = z;
        x = p.x * cz - p.y * sz;
        y = p.x * sz + p.y * cz;
        p.x = x; p.y = y;
        return p;
    };

    constexpr float camDist = 3.2f;
    float maxScale = camDist / (camDist - 1.f);
    float Rs = R / maxScale;

    std::vector<CCPoint> pts;
    pts.reserve(m.verts.size());
    for (auto const& v : m.verts) {
        Vec3 r = rotate(v);
        float f = camDist / (camDist - r.z);
        pts.push_back(CCPoint(r.x * f * Rs, r.y * f * Rs));
    }

    std::vector<Seg> out;
    out.reserve(m.edges.size());
    for (auto const& e : m.edges) {
        out.push_back({pts[e.first], pts[e.second]});
    }
    return out;
}

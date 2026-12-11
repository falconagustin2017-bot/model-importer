#pragma once

#include <Geode/Geode.hpp>
#include "Model.hpp"

using namespace geode::prelude;

// Draws the model into a CCDrawNode, either as traced lines only (wireframe) or as shaded faces.
class ModelView : public CCNode {
protected:
    Model m_model;
    Vec3 m_angle{0.f, 0.f, 0.f}; // degrees
    bool m_wireframe = true;
    CCDrawNode* m_draw = nullptr;
    float m_w = 0.f, m_h = 0.f;

    bool init(float w, float h) {
        if (!CCNode::init()) return false;
        m_w = w;
        m_h = h;
        this->setContentSize({w, h});
        m_draw = CCDrawNode::create();
        this->addChild(m_draw);
        return true;
    }

public:
    static ModelView* create(float w, float h) {
        auto ret = new ModelView();
        if (ret->init(w, h)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    Vec3 getAngle() const { return m_angle; }
    bool isWireframe() const { return m_wireframe; }
    bool hasModel() const { return !m_model.empty(); }
    Model const& getModel() const { return m_model; }

    void setModel(Model m) {
        m_model = std::move(m);
        this->redraw();
    }
    void setAngle(Vec3 deg) {
        m_angle = deg;
        this->redraw();
    }
    void setWireframe(bool on) {
        m_wireframe = on;
        this->redraw();
    }

    void redraw() {
        m_draw->clear();
        if (m_model.empty()) return;

        auto mod = Mod::get();
        auto col = mod->getSettingValue<ccColor3B>("wire-color");
        float thickness = static_cast<float>(mod->getSettingValue<double>("line-thickness"));

        constexpr float kPi = 3.14159265358979f;
        float ax = m_angle.x * kPi / 180.f, ay = m_angle.y * kPi / 180.f, az = m_angle.z * kPi / 180.f;
        float sx = std::sin(ax), cx = std::cos(ax);
        float sy = std::sin(ay), cy = std::cos(ay);
        float sz = std::sin(az), cz = std::cos(az);

        // Rotate X, then Y, then Z.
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

        std::vector<Vec3> rv;
        rv.reserve(m_model.verts.size());
        for (auto const& v : m_model.verts) rv.push_back(rotate(v));

        // Perspective projection (camera on +Z looking at the origin).
        constexpr float camDist = 3.2f;
        float maxScale = camDist / (camDist - 1.f);
        float R = 0.5f * std::min(m_w, m_h) * 0.9f / maxScale;
        float ox = m_w / 2.f, oy = m_h / 2.f;

        std::vector<CCPoint> pts(rv.size());
        for (size_t i = 0; i < rv.size(); i++) {
            float f = camDist / (camDist - rv[i].z);
            pts[i] = CCPoint(ox + rv[i].x * f * R, oy + rv[i].y * f * R);
        }

        float cr = col.r / 255.f, cg = col.g / 255.f, cb = col.b / 255.f;

        if (m_wireframe) {
            // Lines only: trace every edge. Nearer edges are brighter for a bit of depth.
            for (auto const& e : m_model.edges) {
                float z = (rv[e.first].z + rv[e.second].z) * 0.5f; // -1..1
                float a = 0.30f + 0.70f * (z + 1.f) * 0.5f;
                m_draw->drawSegment(pts[e.first], pts[e.second], thickness * 0.5f, ccc4f(cr, cg, cb, a));
            }
        } else {
            // Filled faces, painter's algorithm (far to near) with simple lighting.
            struct Item { float z; size_t face; };
            std::vector<Item> order;
            order.reserve(m_model.faces.size());
            for (size_t i = 0; i < m_model.faces.size(); i++) {
                auto const& f = m_model.faces[i];
                if (f.size() < 3) continue;
                float z = 0.f;
                for (auto id : f) z += rv[id].z;
                order.push_back({z / f.size(), i});
            }
            std::sort(order.begin(), order.end(), [](Item const& a, Item const& b) { return a.z < b.z; });

            for (auto const& it : order) {
                auto const& f = m_model.faces[it.face];
                Vec3 a = rv[f[0]], b = rv[f[1]], c = rv[f[2]];
                Vec3 u{b.x - a.x, b.y - a.y, b.z - a.z};
                Vec3 v{c.x - a.x, c.y - a.y, c.z - a.z};
                Vec3 n{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
                float len = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
                float shade = 0.25f;
                if (len > 0.0000001f) shade += 0.75f * std::abs(n.z / len);
                ccColor4F fill = ccc4f(cr * shade, cg * shade, cb * shade, 1.f);
                for (size_t k = 1; k + 1 < f.size(); k++) {
                    CCPoint tri[3] = {pts[f[0]], pts[f[k]], pts[f[k + 1]]};
                    m_draw->drawPolygon(tri, 3, fill, 0.5f, fill);
                }
            }
        }
    }
};

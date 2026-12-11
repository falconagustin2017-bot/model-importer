#pragma once

#include <Geode/Geode.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

struct Vec3 {
    float x = 0.f, y = 0.f, z = 0.f;
};

struct Model {
    std::string name;
    std::vector<Vec3> verts;
    std::vector<std::vector<uint32_t>> faces;
    std::vector<std::pair<uint32_t, uint32_t>> edges; // unique edges (a < b)

    bool empty() const { return verts.empty(); }

    // Build the unique edge list from the faces (this is what the wireframe traces).
    void buildEdges() {
        std::set<std::pair<uint32_t, uint32_t>> set;
        for (auto const& f : faces) {
            size_t n = f.size();
            for (size_t i = 0; i < n; i++) {
                uint32_t a = f[i], b = f[(i + 1) % n];
                if (a == b) continue;
                set.insert({std::min(a, b), std::max(a, b)});
            }
        }
        edges.assign(set.begin(), set.end());
    }

    // Center the model on the origin and scale it so it fits in a unit sphere.
    void normalize() {
        if (verts.empty()) return;
        Vec3 mn = verts[0], mx = verts[0];
        for (auto const& v : verts) {
            mn.x = std::min(mn.x, v.x); mn.y = std::min(mn.y, v.y); mn.z = std::min(mn.z, v.z);
            mx.x = std::max(mx.x, v.x); mx.y = std::max(mx.y, v.y); mx.z = std::max(mx.z, v.z);
        }
        Vec3 c{(mn.x + mx.x) / 2, (mn.y + mx.y) / 2, (mn.z + mx.z) / 2};
        float r = 0.f;
        for (auto& v : verts) {
            v.x -= c.x; v.y -= c.y; v.z -= c.z;
            r = std::max(r, std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z));
        }
        if (r > 0.0000001f) {
            for (auto& v : verts) { v.x /= r; v.y /= r; v.z /= r; }
        }
    }
};

namespace modelio {

    inline geode::Result<Model> parseObj(std::string const& text) {
        Model m;
        std::istringstream ss(text);
        std::string line;
        while (std::getline(ss, line)) {
            if (line.size() < 2) continue;
            std::istringstream ls(line);
            std::string tag;
            ls >> tag;
            if (tag == "v") {
                Vec3 v;
                ls >> v.x >> v.y >> v.z;
                m.verts.push_back(v);
            } else if (tag == "f" || tag == "l") {
                std::vector<uint32_t> idx;
                std::string tok;
                while (ls >> tok) {
                    int i = std::atoi(tok.c_str()); // stops at the first '/'
                    if (i < 0) i = static_cast<int>(m.verts.size()) + i;
                    else i -= 1;
                    if (i < 0 || i >= static_cast<int>(m.verts.size())) continue;
                    idx.push_back(static_cast<uint32_t>(i));
                }
                if (idx.size() >= 2) m.faces.push_back(std::move(idx));
            }
        }
        if (m.verts.empty()) return geode::Err("The OBJ file has no vertices.");
        return geode::Ok(std::move(m));
    }

    // Merges duplicate vertices (STL stores every triangle separately).
    struct VertexWelder {
        Model* model;
        std::map<std::tuple<long long, long long, long long>, uint32_t> lookup;
        uint32_t add(Vec3 v) {
            auto key = std::make_tuple(
                static_cast<long long>(std::llround(v.x * 10000.0)),
                static_cast<long long>(std::llround(v.y * 10000.0)),
                static_cast<long long>(std::llround(v.z * 10000.0))
            );
            auto it = lookup.find(key);
            if (it != lookup.end()) return it->second;
            uint32_t id = static_cast<uint32_t>(model->verts.size());
            model->verts.push_back(v);
            lookup[key] = id;
            return id;
        }
    };

    inline geode::Result<Model> parseStl(std::vector<uint8_t> const& data) {
        Model m;
        VertexWelder weld{&m, {}};

        bool binary = false;
        if (data.size() >= 84) {
            uint32_t count = 0;
            std::memcpy(&count, data.data() + 80, 4);
            if (84ull + 50ull * count == data.size()) binary = true;
        }

        if (binary) {
            uint32_t count = 0;
            std::memcpy(&count, data.data() + 80, 4);
            size_t off = 84;
            for (uint32_t t = 0; t < count; t++, off += 50) {
                float f[12];
                std::memcpy(f, data.data() + off, 48);
                std::vector<uint32_t> tri;
                for (int k = 0; k < 3; k++) {
                    tri.push_back(weld.add({f[3 + k * 3], f[4 + k * 3], f[5 + k * 3]}));
                }
                m.faces.push_back(std::move(tri));
            }
        } else {
            std::string text(data.begin(), data.end());
            std::istringstream ss(text);
            std::string word;
            std::vector<uint32_t> tri;
            while (ss >> word) {
                if (word == "vertex") {
                    Vec3 v;
                    ss >> v.x >> v.y >> v.z;
                    tri.push_back(weld.add(v));
                    if (tri.size() == 3) {
                        m.faces.push_back(tri);
                        tri.clear();
                    }
                }
            }
        }
        if (m.verts.empty()) return geode::Err("The STL file has no triangles.");
        return geode::Ok(std::move(m));
    }

    inline geode::Result<Model> loadModel(std::filesystem::path const& path) {
        using namespace geode;
        auto ext = utils::string::toLower(utils::string::pathToString(path.extension()));

        auto bytes = utils::file::readBinary(path);
        if (bytes.isErr()) return Err("Could not read file: " + bytes.unwrapErr());
        auto const& data = bytes.unwrap();

        Result<Model> res = Err("Unsupported format. Use .obj or .stl");
        if (ext == ".obj") {
            res = parseObj(std::string(data.begin(), data.end()));
        } else if (ext == ".stl") {
            res = parseStl(data);
        } else {
            return res;
        }
        if (res.isErr()) return res;

        Model m = std::move(res.unwrap());
        m.name = utils::string::pathToString(path.filename());
        m.buildEdges();
        m.normalize();
        return Ok(std::move(m));
    }

} // namespace modelio

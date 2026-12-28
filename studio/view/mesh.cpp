#include "studio/view/mesh.h"

#include "studio/terrain/landscape_looks.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace boron::studio {

namespace {

constexpr float kPi = 3.14159265358979f;
constexpr int kSegments = 28;

glm::vec3 Circle(int i, float z = 0) {
    const float a = 2 * kPi * static_cast<float>(i) / kSegments;
    return {std::cos(a), std::sin(a), z};
}

void Quad(MeshData& m, uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    m.indices.insert(m.indices.end(), {a, b, c, a, c, d});
}

void Disk(MeshData& m, float z, float nz) {
    const auto base = static_cast<uint32_t>(m.vertices.size());
    m.vertices.push_back({{0, 0, z}, {0, 0, nz}});
    for (int i = 0; i <= kSegments; ++i) m.vertices.push_back({Circle(i, z), {0, 0, nz}});
    for (uint32_t i = 1; i <= kSegments; ++i) m.indices.insert(m.indices.end(), {base, base + i, base + i + 1});
}

// Nearest non-negative root of a*t^2 + 2*b*t + c = 0, or -1.
float NearestRoot(float a, float b, float c) {
    if (a < 1e-12f) return -1;
    const float d = b * b - a * c;
    if (d < 0) return -1;
    const float s = std::sqrt(d);
    if (-b - s >= 0) return (-b - s) / a;
    return -b + s >= 0 ? (-b + s) / a : -1;
}

float Nearer(float a, float b) {
    if (a < 0) return b;
    return b < 0 ? a : std::min(a, b);
}

}  // namespace

uint32_t PackColor(glm::vec3 c) {
    const auto u8 = [](float v) { return static_cast<uint32_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
    return u8(c.r) | (u8(c.g) << 8) | (u8(c.b) << 16) | 0xFF000000u;
}

glm::mat4 ToGlm(const core::Rigid& r) {
    glm::mat4 m(1.0f);
    for (int c = 0; c < 3; ++c) {
        for (int row = 0; row < 3; ++row) m[c][row] = r.rot[static_cast<size_t>(row)][static_cast<size_t>(c)];
    }
    m[3] = glm::vec4(ToGlm(r.pos), 1.0f);
    return m;
}

MeshData MakeBox() {
    MeshData m;
    for (int axis = 0; axis < 3; ++axis) {
        for (float sign : {-1.0f, 1.0f}) {
            glm::vec3 n(0), u(0), v(0);
            n[axis] = sign;
            u[(axis + 1) % 3] = 1;
            v[(axis + 2) % 3] = 1;
            const auto b = static_cast<uint32_t>(m.vertices.size());
            m.vertices.push_back({n - u - v, n});
            m.vertices.push_back({n + u - v, n});
            m.vertices.push_back({n + u + v, n});
            m.vertices.push_back({n - u + v, n});
            Quad(m, b, b + 1, b + 2, b + 3);
        }
    }
    return m;
}

MeshData MakeSphere() {
    MeshData m;
    constexpr int kRings = 14;
    for (int r = 0; r <= kRings; ++r) {
        const float phi = kPi * static_cast<float>(r) / kRings;
        for (int i = 0; i <= kSegments; ++i) {
            const glm::vec3 p = Circle(i) * std::sin(phi) + glm::vec3(0, 0, std::cos(phi));
            m.vertices.push_back({p, p});
        }
    }
    for (uint32_t r = 0; r < kRings; ++r) {
        for (uint32_t i = 0; i < kSegments; ++i) {
            const uint32_t a = r * (kSegments + 1) + i;
            Quad(m, a, a + kSegments + 1, a + kSegments + 2, a + 1);
        }
    }
    return m;
}

MeshData MakeCylinder() {
    MeshData m;
    for (int i = 0; i <= kSegments; ++i) {
        m.vertices.push_back({Circle(i, -1), Circle(i)});
        m.vertices.push_back({Circle(i, 1), Circle(i)});
    }
    for (uint32_t i = 0; i < kSegments; ++i) Quad(m, i * 2, i * 2 + 2, i * 2 + 3, i * 2 + 1);
    Disk(m, 1, 1);
    Disk(m, -1, -1);
    return m;
}

MeshData MakeCone() {
    MeshData m;
    for (int i = 0; i <= kSegments; ++i) {
        const glm::vec3 n = glm::normalize(Circle(i, 1));
        m.vertices.push_back({Circle(i), n});
        m.vertices.push_back({{0, 0, 1}, n});
    }
    for (uint32_t i = 0; i < kSegments; ++i) m.indices.insert(m.indices.end(), {i * 2, i * 2 + 2, i * 2 + 1});
    Disk(m, 0, -1);
    return m;
}

uint32_t PackRgba(const glm::vec4& c) {
    const auto u8 = [](float v) { return static_cast<uint32_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
    return u8(c.r) | (u8(c.g) << 8) | (u8(c.b) << 16) | (u8(c.a) << 24);
}

std::vector<Vertex> MakeTerrainGrid(const core::GroundView& g, bool fine) {
    std::vector<Vertex> out;
    if (!g) return out;
    const int most = std::max(g.width, g.height);
    const int step = fine ? std::max(2, most / 64) : std::max(8, most / 32);
    const int piece = std::max(1, most / 512);  // a line of a huge ground does not need every point
    const auto add = [&](int x, int y, int line) {
        out.push_back({{g.XOf(x), g.YOf(y), g.At(x, y) + 0.02f}, {0, 0, 1}, PackRgba({0.62f, 0.70f, 0.82f, line % (step * 4) == 0 ? 0.45f : 0.16f})});
    };
    for (int y = 0; y < g.height; y += step) {
        for (int x = 0; x + 1 < g.width; x += piece) {
            add(x, y, y);
            add(std::min(x + piece, g.width - 1), y, y);
        }
    }
    for (int x = 0; x < g.width; x += step) {
        for (int y = 0; y + 1 < g.height; y += piece) {
            add(x, y, x);
            add(x, std::min(y + piece, g.height - 1), x);
        }
    }
    return out;
}

std::vector<Vertex> MakeTerrainRows(const core::GroundView& g, core::LandscapeKind landscape, int first, int count) {
    const auto color = LookOf(landscape).ground;
    const float half = 0.5f * std::min(g.LengthX(), g.LengthY());
    std::vector<Vertex> out;
    if (!g) return out;
    out.reserve(static_cast<size_t>(count) * static_cast<size_t>(g.width));
    for (int y = first; y < first + count; ++y) {
        for (int x = 0; x < g.width; ++x) {
            Vertex v;
            v.pos = {g.XOf(x), g.YOf(y), g.At(x, y)};
            v.normal = glm::normalize(glm::vec3(g.At(x - 1, y) - g.At(x + 1, y), g.At(x, y - 1) - g.At(x, y + 1), 2 * g.cell));
            v.rgba = PackColor(color({v.pos, v.normal.z, half, g.cell}));
            out.push_back(v);
        }
    }
    return out;
}

MeshData MakeTerrain(const core::ProjectData& p) {
    MeshData m;
    const core::GroundView g(p);
    if (!g) return m;
    m.vertices = MakeTerrainRows(g, p.landscape, 0, g.height);
    m.indices.reserve(static_cast<size_t>(g.width - 1) * static_cast<size_t>(g.height - 1) * 6);
    for (int y = 0; y + 1 < g.height; ++y) {
        for (int x = 0; x + 1 < g.width; ++x) {
            const auto a = static_cast<uint32_t>(g.Index(x, y)), dw = static_cast<uint32_t>(g.width);
            Quad(m, a, a + 1, a + dw + 1, a + dw);
        }
    }
    return m;
}

float RaycastTerrain(const core::GroundView& ground, const Ray& ray, float max_dist) {
    if (!ground) return -1;
    const auto above = [&](float t) {
        const glm::vec3 q = ray.origin + ray.dir * t;
        return q.z - ground.HeightAt(q.x, q.y);
    };
    const auto inside = [&](float t) {
        const glm::vec3 q = ray.origin + ray.dir * t;
        return ground.Contains({q.x, q.y});
    };
    const float step = std::max(0.05f, ground.cell * 0.5f);
    float prev = 0;
    float prev_h = above(0);
    for (float t = step; t < max_dist; t += step) {
        const float now = above(t);
        if (prev_h > 0 && now <= 0) {
            float lo = prev, hi = t;
            for (int i = 0; i < 24; ++i) {
                const float mid = 0.5f * (lo + hi);
                (above(mid) > 0 ? lo : hi) = mid;
            }
            return inside(hi) ? hi : -1;
        }
        prev = t;
        prev_h = now;
    }
    return -1;
}

float RaycastShape(core::ProxyShape shape, const core::Vec3& half, const glm::mat4& to_local, const Ray& ray) {
    const glm::vec3 o(to_local * glm::vec4(ray.origin, 1)), d(to_local * glm::vec4(ray.dir, 0));
    const float r = half[0], hz = half[2];
    const auto sphere = [&](float cz) {
        const glm::vec3 q = o - glm::vec3(0, 0, cz);
        return NearestRoot(glm::dot(d, d), glm::dot(q, d), glm::dot(q, q) - r * r);
    };
    switch (shape) {
        case core::ProxyShape::Sphere: return sphere(0);
        case core::ProxyShape::Box: {
            float t0 = 0, t1 = 1e9f;
            for (int i = 0; i < 3; ++i) {
                const float e = half[static_cast<size_t>(i)];
                if (std::abs(d[i]) < 1e-9f) {
                    if (std::abs(o[i]) > e) return -1;
                    continue;
                }
                float a = (-e - o[i]) / d[i], b = (e - o[i]) / d[i];
                if (a > b) std::swap(a, b);
                t0 = std::max(t0, a);
                t1 = std::min(t1, b);
            }
            return t0 <= t1 ? t0 : -1;
        }
        case core::ProxyShape::Capsule:
        case core::ProxyShape::Cylinder: break;
    }
    float t = NearestRoot(d.x * d.x + d.y * d.y, o.x * d.x + o.y * d.y, o.x * o.x + o.y * o.y - r * r);
    if (t >= 0 && std::abs(o.z + d.z * t) > hz) t = -1;
    if (shape == core::ProxyShape::Capsule) return Nearer(t, Nearer(sphere(hz), sphere(-hz)));
    if (std::abs(d.z) > 1e-9f) {
        for (float cap : {-hz, hz}) {
            const float s = (cap - o.z) / d.z;
            const glm::vec3 q = o + d * s;
            if (s >= 0 && q.x * q.x + q.y * q.y <= r * r) t = Nearer(t, s);
        }
    }
    return t;
}

}  // namespace boron::studio

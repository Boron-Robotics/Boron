#pragma once

#include "studio/view/renderer.h"

#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>

// What the 3D view and the components in it draw with: a renderer, the basic meshes, and where the camera is.
namespace boron::studio {

inline glm::vec4 Rgba(const ImVec4& c, float a = 1.0f) { return {c.x, c.y, c.z, a}; }
inline glm::mat4 ScaleBy(const glm::mat4& m, const glm::vec3& s) { return glm::scale(m, s); }
// Turns a mesh that points along +Z so that it points along +X.
inline glm::mat4 AlongX(const glm::mat4& m) { return m * glm::mat4({0, 1, 0, 0}, {0, 0, 1, 0}, {1, 0, 0, 0}, {0, 0, 0, 1}); }
// The darker shade of a component's color, for its second part.
inline glm::vec4 Darker(const glm::vec4& c) { return c * glm::vec4(0.55f, 0.55f, 0.55f, 1); }

struct Pen {
    SceneRenderer& renderer;
    MeshId box, sphere, cylinder, cone;
    glm::vec3 eye;

    // Above everything else.
    void Line(const glm::vec3& a, const glm::vec3& b, const glm::vec4& color) const { renderer.Line(a, b, color, true); }
    void Arrow(const glm::vec3& from, const glm::vec3& to, const glm::vec4& color) const;
    // A cylinder along the +X of `at`, with its middle at `x`. All measures are shares of `size`.
    void Tube(const glm::mat4& at, float size, float x, float radius, float half_length, const glm::vec4& color) const;
};

}  // namespace boron::studio

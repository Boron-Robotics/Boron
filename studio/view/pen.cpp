#include "studio/view/pen.h"

namespace boron::studio {

void Pen::Arrow(const glm::vec3& from, const glm::vec3& to, const glm::vec4& color) const {
    const glm::vec3 back = (from - to) * 0.2f, across = glm::cross(to - from, eye - from);
    if (glm::length(back) < 1e-5f) return;
    Line(from, to, color);
    if (glm::length(across) < 1e-9f) return;  // it points at the camera
    const glm::vec3 side = glm::normalize(across) * glm::length(back) * 0.5f;
    Line(to, to + back + side, color);
    Line(to, to + back - side, color);
}

void Pen::Tube(const glm::mat4& at, float size, float x, float radius, float half_length, const glm::vec4& color) const {
    renderer.Mesh(cylinder, ScaleBy(AlongX(glm::translate(at, {x * size, 0, 0})), glm::vec3(radius, radius, half_length) * size), color);
}

}  // namespace boron::studio

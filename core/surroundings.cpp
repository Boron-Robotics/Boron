#include "core/surroundings.h"

#include "core/scene_compiler.h"
#include "core/scene_ops.h"

#include <mujoco/mujoco.h>

#include <map>

namespace boron::core {

struct Surroundings::State {
    struct DataDeleter {
        void operator()(mjData* d) const { mj_deleteData(d); }
    };
    CompiledScene scene;
    std::unique_ptr<mjData, DataDeleter> data;
    std::map<std::string, int, std::less<>> geoms;  // of the ids
};

Surroundings::Surroundings() : s_(std::make_unique<State>()) {}
Surroundings::~Surroundings() = default;

std::unique_ptr<Surroundings> Surroundings::Create(const ProjectData& project, std::string& out_error) {
    ProjectData p = WithoutHidden(project);
    // The robot stays where it is built, instead of at a spawn point, and nothing in it moves.
    TriggerVolume start{.id = "start", .name = "start"};
    start.pos = p.robot_pose.pos;
    p.robot_fixed = true;
    p.engines.clear();
    p.sensors.clear();
    // Shapes get the names of their things, and only ids are never there twice.
    for (auto& t : p.triggers) {
        const Rigid at = *EntityFrame(p, t.id);
        t.pos = at.pos;
        t.rot_deg = EulerDegFromMat(at.rot);
    }
    for (auto& t : p.triggers) t.parent_id.clear();
    p.triggers.insert(p.triggers.begin(), start);
    const auto name = [](auto& things) { for (auto& e : things) e.name = e.id; };
    name(p.triggers);
    name(p.obstacles);
    name(p.parts);
    for (auto& part : p.parts) part.roll = RollKind::None;

    std::unique_ptr<Surroundings> out(new Surroundings);
    State& s = *out->s_;
    if (!CompileScene(p, Driver::Hand, s.scene, out_error)) return nullptr;
    const mjModel* m = s.scene.model.get();
    s.data.reset(mj_makeData(m));
    if (!s.data) {
        out_error = "Out of memory";
        return nullptr;
    }
    mj_resetDataKeyframe(m, s.data.get(), 0);
    mj_forward(m, s.data.get());
    for (int g = 0; g < m->ngeom; ++g) if (const char* id = mj_id2name(m, mjOBJ_GEOM, g)) s.geoms.emplace(id, g);
    return out;
}

std::optional<Surroundings::Hit> Surroundings::Look(const Vec3& from, const Vec3& dir, float reach, const std::set<std::string>& ignored, uint32_t groups) const {
    constexpr float kPast = 1e-4f;  // m, to get out of the surface of what is ignored
    constexpr int kMostIgnored = 200;
    const mjModel* m = s_->scene.model.get();
    mjtByte counts[mjNGROUP];
    for (int g = 0; g < mjNGROUP; ++g) counts[g] = g != kGeomGroupTrigger && (groups >> g & 1);
    const Vec3 along = Normalized(dir, {1, 0, 0});
    const mjtNum ray[3] = {along[0], along[1], along[2]};
    float gone = 0;
    for (int i = 0; i < kMostIgnored && gone < reach; ++i) {
        const Vec3 at = from + along * gone;
        const mjtNum origin[3] = {at[0], at[1], at[2]};
        int geom = -1;
        mjtNum distance = -1;
        mj_multiRay(m, s_->data.get(), origin, ray, counts, 1, -1, &geom, &distance, nullptr, 1, static_cast<mjtNum>(reach - gone));
        if (geom < 0 || distance < 0) return std::nullopt;
        gone += static_cast<float>(distance);
        const char* name = mj_id2name(m, mjOBJ_GEOM, geom);
        const std::string id = name ? name : "";
        if (!ignored.contains(id)) return Hit{id == kTerrainGeom ? std::string() : id, gone};
        gone += kPast;
    }
    return std::nullopt;
}

std::optional<float> Surroundings::Gap(std::string_view a, std::string_view b, float reach) const {
    const auto first = s_->geoms.find(a), second = s_->geoms.find(b);
    if (first == s_->geoms.end() || second == s_->geoms.end() || first == second) return std::nullopt;
    const mjtNum gap = mj_geomDistance(s_->scene.model.get(), s_->data.get(), first->second, second->second, reach, nullptr);
    return gap < static_cast<mjtNum>(reach) ? std::optional(static_cast<float>(gap)) : std::nullopt;
}

}  // namespace boron::core

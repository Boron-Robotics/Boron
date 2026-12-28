#include "studio/terrain/landscape_looks.h"

#include "core/terrain/noise.h"
#include "core/text.h"

namespace boron::studio {

namespace {

using core::Bumps;
using core::Ease;
using core::LandscapeKind;

// From 0 to 1 between two values.
float Between(float from, float to, float v) { return Ease((v - from) / (to - from)); }

// Large and small patches, from -1 to 1.
float Patches(const GroundPoint& p) {
    const float large = 0.16f * p.half, small = 3 * p.cell;
    return 0.65f * Bumps(p.pos.x / large + 40, p.pos.y / large + 17) + 0.35f * Bumps(p.pos.x / small + 9, p.pos.y / small + 31);
}
// The same color, a bit lighter or darker.
glm::vec3 Uneven(const glm::vec3& color, float patches, float share) { return color * (1 + share * patches); }

glm::vec3 Plain(const GroundPoint& p) {
    return glm::mix(glm::vec3(0.20f, 0.235f, 0.29f), glm::vec3(0.34f, 0.39f, 0.47f), std::clamp(p.pos.z / 14.0f, 0.0f, 1.0f));
}

glm::vec3 Grass(const GroundPoint& p) {
    const float patches = Patches(p);
    const glm::vec3 green = glm::mix(glm::vec3(0.24f, 0.36f, 0.17f), glm::vec3(0.40f, 0.46f, 0.21f), Between(-0.7f, 0.8f, patches));
    return glm::mix(green, glm::vec3(0.36f, 0.30f, 0.21f), Between(0.95f, 0.85f, p.up));
}

glm::vec3 Sand(const GroundPoint& p) {
    const glm::vec3 sand = glm::mix(glm::vec3(0.62f, 0.45f, 0.27f), glm::vec3(0.80f, 0.63f, 0.40f), Between(-0.04f, 0.06f, p.pos.z / p.half));
    return Uneven(glm::mix(sand, glm::vec3(0.66f, 0.45f, 0.26f), Between(0.97f, 0.88f, p.up)), Patches(p), 0.06f);
}

glm::vec3 Stone(const GroundPoint& p) {
    const glm::vec3 soil = Uneven({0.40f, 0.30f, 0.23f}, Patches(p), 0.14f), rock = Uneven({0.50f, 0.45f, 0.41f}, Patches(p), 0.10f);
    return glm::mix(soil, rock, Between(0.97f, 0.80f, p.up));
}

glm::vec3 Alpine(const GroundPoint& p) {
    const float patches = Patches(p), high = p.pos.z / p.half + 0.03f * patches;
    const glm::vec3 grass = glm::mix(glm::vec3(0.20f, 0.33f, 0.17f), glm::vec3(0.33f, 0.40f, 0.21f), Between(-0.7f, 0.8f, patches));
    const glm::vec3 rock = Uneven({0.40f, 0.39f, 0.40f}, patches, 0.12f), snow = {0.88f, 0.91f, 0.96f};
    const glm::vec3 ground = glm::mix(grass, rock, std::max(Between(0.90f, 0.78f, p.up), Between(0.14f, 0.22f, high)));
    return glm::mix(ground, snow, Between(0.25f, 0.30f, high) * Between(0.55f, 0.72f, p.up));
}

glm::vec3 MoonDust(const GroundPoint& p) {
    return Uneven(glm::mix(glm::vec3(0.33f, 0.33f, 0.35f), glm::vec3(0.52f, 0.52f, 0.53f), Between(-0.07f, 0.05f, p.pos.z / p.half)), Patches(p), 0.09f);
}

constexpr LandscapeLook kFlat = {LandscapeKind::Flat, "Flat", "landscape.flat", "landscape.flat_hint", ui::ColorFromHex("#8592A6"), Plain};
constexpr LandscapeLook kMeadow = {LandscapeKind::Meadow, "Meadow", "landscape.meadow", "landscape.meadow_hint", ui::ColorFromHex("#8FBF5A"), Grass};
constexpr LandscapeLook kDesert = {LandscapeKind::Desert, "Desert", "landscape.desert", "landscape.desert_hint", ui::ColorFromHex("#E0B070"), Sand};
constexpr LandscapeLook kRocky = {LandscapeKind::Rocky, "Rocky", "landscape.rocky", "landscape.rocky_hint", ui::ColorFromHex("#B98F72"), Stone};
constexpr LandscapeLook kMountains = {LandscapeKind::Mountains, "Mountains", "landscape.mountains", "landscape.mountains_hint", ui::ColorFromHex("#6FAE8A"), Alpine};
constexpr LandscapeLook kMoon = {LandscapeKind::Moon, "Moon", "landscape.moon", "landscape.moon_hint", ui::ColorFromHex("#C9CBD1"), MoonDust};
constexpr const LandscapeLook* kAll[] = {&kFlat, &kMeadow, &kDesert, &kRocky, &kMountains, &kMoon};

}  // namespace

const LandscapeLook& LookOf(LandscapeKind kind) { return *kAll[static_cast<size_t>(kind)]; }
std::span<const LandscapeLook* const> AllLandscapeLooks() { return kAll; }

void UseLandscape(Editor& ed, LandscapeKind kind) {
    core::ApplyLandscape(ed.project, kind);
    ed.Changed();
    ed.toast.Show(core::Say("landscape.done", {{"name", core::Word(LookOf(kind).name)}}));
}

}  // namespace boron::studio

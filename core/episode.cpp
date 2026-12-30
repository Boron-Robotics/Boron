#include "core/episode.h"

#include "core/file_io.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

namespace boron::core {
namespace {

static_assert(std::endian::native == std::endian::little, "episode files are little-endian");
constexpr uint32_t kMagic = 0x32504542;       // "BEP2"
constexpr uint32_t kMagicWindy = 0x33504542;  // "BEP3": the same, and then the winds
constexpr uint32_t kMaxPerFrame = 100000;

struct Header {
    uint32_t magic = kMagic, robot = 0;
    uint64_t number = 0;
    uint32_t end = 0;
    float score = 0, frame_seconds = 0;
    uint32_t parts = 0, objects = 0, engines = 0;  // the last one was always 0 once, so older files still open
};
static_assert(sizeof(Header) == 40);

}  // namespace

Rigid Episode::Pose(size_t frame, size_t item) const {
    const float* v = poses.data() + 7 * (frame * PerFrame() + item);
    return {MatFromQuat({v[3], v[4], v[5], v[6]}), {v[0], v[1], v[2]}};
}

Rigid Episode::PoseAt(double seconds, size_t item) const {
    const double at = std::clamp(seconds / static_cast<double>(frame_seconds), 0.0, static_cast<double>(Frames() - 1));
    const size_t frame = std::min(static_cast<size_t>(at), Frames() - 1), next = std::min(frame + 1, Frames() - 1);
    const float t = static_cast<float>(at - static_cast<double>(frame));
    const float* a = poses.data() + 7 * (frame * PerFrame() + item);
    const float* b = poses.data() + 7 * (next * PerFrame() + item);
    // The same rotation has two signs. The shorter way has the matching one.
    const float sign = a[3] * b[3] + a[4] * b[4] + a[5] * b[5] + a[6] * b[6] < 0 ? -1.0f : 1.0f;
    float v[7], length = 0;
    for (int i = 0; i < 7; ++i) v[i] = a[i] + t * ((i < 3 ? 1.0f : sign) * b[i] - a[i]);
    for (int i = 3; i < 7; ++i) length += v[i] * v[i];
    length = std::sqrt(length);
    if (!(length > 1e-6f)) return Pose(frame, item);
    return {MatFromQuat({v[3] / length, v[4] / length, v[5] / length, v[6] / length}), {v[0], v[1], v[2]}};
}

float Episode::PowerAt(double seconds, size_t engine) const {
    const double at = std::clamp(seconds / static_cast<double>(frame_seconds), 0.0, static_cast<double>(Frames() - 1));
    const size_t frame = std::min(static_cast<size_t>(at), Frames() - 1), next = std::min(frame + 1, Frames() - 1);
    return std::lerp(powers[frame * engines + engine], powers[next * engines + engine], static_cast<float>(at - static_cast<double>(frame)));
}

Episode::WindSpeed Episode::WindAt(double seconds) const {
    const double at = std::clamp(seconds / static_cast<double>(frame_seconds), 0.0, static_cast<double>(Frames() - 1));
    const size_t frame = std::min(static_cast<size_t>(at), Frames() - 1), next = std::min(frame + 1, Frames() - 1);
    const float t = static_cast<float>(at - static_cast<double>(frame));
    return {std::lerp(winds[2 * frame], winds[2 * next], t), std::lerp(winds[2 * frame + 1], winds[2 * next + 1], t)};
}

void Episode::Add(const Rigid& pose) {
    const auto q = QuatFromMat(pose.rot);
    poses.insert(poses.end(), {pose.pos[0], pose.pos[1], pose.pos[2], q[0], q[1], q[2], q[3]});
}

bool SaveEpisode(const Episode& e, const std::filesystem::path& file, std::string& out_error) {
    const Header h{e.winds.empty() ? kMagic : kMagicWindy, e.robot, e.number, static_cast<uint32_t>(e.end), e.score, e.frame_seconds, e.parts,
                   static_cast<uint32_t>(e.objects.size()), e.engines};
    std::string bytes(sizeof(h) + 4 * (e.objects.size() + e.poses.size() + e.powers.size() + e.winds.size()), '\0');
    char* at = bytes.data();
    std::memcpy(at, &h, sizeof(h));
    if (!e.objects.empty()) std::memcpy(at + sizeof(h), e.objects.data(), 4 * e.objects.size());
    if (!e.poses.empty()) std::memcpy(at + sizeof(h) + 4 * e.objects.size(), e.poses.data(), 4 * e.poses.size());
    if (!e.powers.empty()) std::memcpy(at + sizeof(h) + 4 * (e.objects.size() + e.poses.size()), e.powers.data(), 4 * e.powers.size());
    if (!e.winds.empty()) std::memcpy(at + bytes.size() - 4 * e.winds.size(), e.winds.data(), 4 * e.winds.size());
    return ReplaceFile(file, bytes, out_error);
}

bool LoadEpisode(const std::filesystem::path& file, Episode& out, std::string& out_error) {
    std::string bytes;
    if (!ReadFile(file, bytes, out_error)) return false;
    Header h;
    const auto damaged = [&] {
        out_error = "The recording is damaged: " + file.string();
        return false;
    };
    if (bytes.size() < sizeof(h)) return damaged();
    std::memcpy(&h, bytes.data(), sizeof(h));
    const size_t rest = bytes.size() - sizeof(h);
    const bool windy = h.magic == kMagicWindy;
    if ((h.magic != kMagic && !windy) || h.parts > kMaxPerFrame || h.objects > kMaxPerFrame || h.engines > kMaxPerFrame || !(h.frame_seconds > 0) ||
        !std::isfinite(h.frame_seconds) || h.end >= kEpisodeEnds || rest < 4 * size_t{h.objects}) return damaged();
    const size_t poses = 28 * (size_t{h.parts} + h.objects), frame = poses + 4 * size_t{h.engines} + (windy ? 8 : 0), data = rest - 4 * size_t{h.objects};
    if (poses == 0 || data == 0 || data % frame != 0) return damaged();
    Episode e;
    e.robot = h.robot;
    e.number = h.number;
    e.end = static_cast<EpisodeEnd>(h.end);
    e.score = h.score;
    e.frame_seconds = h.frame_seconds;
    e.parts = h.parts;
    e.engines = h.engines;
    e.objects.resize(h.objects);
    e.poses.resize(data / frame * (poses / 4));
    e.powers.resize(data / frame * h.engines);
    e.winds.resize(windy ? data / frame * 2 : 0);
    if (h.objects) std::memcpy(e.objects.data(), bytes.data() + sizeof(h), 4 * size_t{h.objects});
    const char* const from = bytes.data() + sizeof(h) + 4 * size_t{h.objects};
    std::memcpy(e.poses.data(), from, 4 * e.poses.size());
    if (!e.powers.empty()) std::memcpy(e.powers.data(), from + 4 * e.poses.size(), 4 * e.powers.size());
    if (windy) std::memcpy(e.winds.data(), bytes.data() + bytes.size() - 4 * e.winds.size(), 4 * e.winds.size());
    out = std::move(e);
    return true;
}

}  // namespace boron::core

#include "studio/components/engines/looks.h"

namespace boron::studio {

namespace {

constexpr const EngineLook* kAll[] = {&engines::kThruster, &engines::kHinge, &engines::kPiston};

}  // namespace

const EngineLook& LookOf(core::EngineKind kind) { return *kAll[static_cast<size_t>(kind)]; }
std::span<const EngineLook* const> AllEngineLooks() { return kAll; }

}  // namespace boron::studio

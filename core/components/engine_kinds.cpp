#include "core/components/engines/engines.h"

namespace boron::core {

namespace {

constexpr const EngineSpec* kAll[] = {&engines::kThruster, &engines::kHinge, &engines::kPiston};

}  // namespace

const EngineSpec& SpecOf(EngineKind kind) { return *kAll[static_cast<size_t>(kind)]; }
std::span<const EngineSpec* const> AllEngineSpecs() { return kAll; }

}  // namespace boron::core

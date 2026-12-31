#include "studio/components/content_folders.h"

#include "studio/ui/components.h"

namespace boron::studio {

using namespace ui;

std::span<const FixedFolder> FixedFolders() {
    using namespace content_folder;
    static const FixedFolder kFolders[] = {
        {kRoot, "content.folder.root", tokens::TextSecondary},
        {kImported, "content.folder.imported", tokens::Accent},
        {kEngines, "entity.engines", tokens::NodeEnginePin},
        {kSensors, "entity.sensors", tokens::NodeInputsPin},
        {kTriggers, "entity.triggers", tokens::Success},
        {kEnvironment, "entity.environment", tokens::NodeActPin},
        {kTerrains, "content.folder.terrains", tokens::Success},
        {kBlueprints, "content.folder.blueprints", tokens::NodeCustomPin},
        {kCheckpoints, "content.folder.checkpoints", tokens::Warning},
    };
    return kFolders;
}

}  // namespace boron::studio

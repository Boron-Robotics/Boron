#include "studio/panels/about_panel.h"

#include "core/scene_compiler.h"
#include "core/text.h"
#include "studio/ui/components.h"

#include <cmath>
#include <string>

namespace boron::studio {

using namespace ui;
using core::tr;

void RenderAbout(bool* open, const core::BuildInfo& info) {
    if (!*open) return;
    constexpr float kWidth = 380.0f, kLogo = 72.0f;
    ModalCard("##about", tr("about.title"), open, kWidth, [&] {
        const auto center = [](float w) { ImGui::SetCursorPosX(std::floor((ImGui::GetWindowWidth() - w) * 0.5f)); };
        Gap(tokens::SpaceSm);
        center(kLogo);
        AppLogo(kLogo);
        Gap(tokens::SpaceSm);
        const std::string version = "Boron v" + std::string(info.version);
        center(MeasureText(TextVariant::HeadingSm, version).x);
        Text(TextVariant::HeadingSm, version);
        Gap(tokens::SpaceSm);
        Paragraph(TextVariant::Label, TextTone::Secondary,
                  tr("about.license"));
        Gap(tokens::SpaceSm);
        PropertyValue(tr("about.system"), info.platform);
        PropertyValue(tr("field.physics"), "MuJoCo " + std::string(core::PhysicsVersion()));
        PropertyValue(tr("about.learning"), "PyTorch");
        PropertyValue(tr("about.interface"), "SDL, Dear ImGui, Tabler Icons");
    });
}

}  // namespace boron::studio

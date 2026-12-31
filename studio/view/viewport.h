#pragma once

#include "core/scene_ops.h"
#include "core/simulation.h"
#include "studio/editor.h"
#include "studio/glb_model.h"
#include "studio/ui/glass.h"
#include "studio/view/backdrop_blur.h"
#include "studio/view/camera.h"
#include "studio/view/mounts.h"
#include "studio/view/pen.h"
#include "studio/view/renderer.h"
#include "studio/view/toolbox_state.h"
#include "studio/view/tools.h"

#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace boron::studio {

// World poses to draw. Edit Mode derives them from the project; a simulation supplies its own.
struct ScenePoses {
    std::vector<core::Rigid> parts;
    std::vector<core::Rigid> obstacles;
    std::vector<core::Rigid> triggers;
    std::vector<float> engine_power;  // -1 to 1 of the max force, only in a simulation
    double seconds = 0;               // since the start, likewise
    std::span<const core::SensorReading> readings;  // likewise
    std::vector<core::AirForce> air;  // on each part, likewise
    core::Vec3 wind = {0, 0, 0};      // m/s
};
ScenePoses EditPoses(const core::ProjectData& p);

// The 3D view: camera, input and scene drawing.
class Viewport {
public:
    explicit Viewport(SDL_GPUDevice* device);

    // Fills the current ImGui window. Overlay widgets drawn afterwards sit on top.
    void EditFrame(Editor& ed);
    // Preview Mode: shows `p`, what is simulated of the project, at `poses`. Things can be selected but not changed.
    void PreviewFrame(Editor& ed, const core::ProjectData& p, const ScenePoses& poses);

    // Train Mode: shows several copies of a scene at once, each in an ImGui window of its own. They share the
    // camera, so turning one turns all. Call StartWatching() first, with the robot where it starts.
    void StartWatching(const core::ProjectData& p, const ScenePoses& start);
    // Returns whether this view was double-clicked.
    bool WatchFrame(const core::ProjectData& p, uint64_t revision, const ScenePoses& poses, int view);
    static constexpr int kMaxViews = SceneRenderer::kMaxViews;

    // While on, the view moves along with the robot in Preview and Train Mode.
    bool follow = true;
    // Whether the sensors' rays are drawn in Preview.
    bool show_rays = true;
    // Whether lift, drag and wind are drawn in Preview.
    bool show_forces = true;
    // Whether the ground on screen is that of `p`. For tests.
    bool ShowsTerrainOf(const core::ProjectData& p) const { return terrain_cache_ == p.terrain_heights; }
    // Whether Edit Mode shows an icon above every engine and sensor.
    bool show_icons = true;
    // Whether the handles move in steps. Ctrl turns it around while it is held.
    Snap snap;
    // Where the icon of an engine or sensor was in the last frame of Edit Mode.
    std::optional<ImVec2> IconAt(std::string_view id) const;
    // Glides to the robot, or stays when there is none.
    void ShowRobot(const core::ProjectData& p, const ScenePoses& poses);

    void RenderGpu(SDL_GPUCommandBuffer* cmd) {
        renderer_.Render(cmd);
        blur_.Render(cmd, renderer_.ViewPicture());
    }
    // The view, blurred, for glass panels on top of it. Only for a frame that has just been drawn.
    ui::Backdrop Behind() { return {blur_.Texture(renderer_.ViewWidth(), renderer_.ViewHeight()), origin_, size_}; }

    // Nearest entity under the ray, or empty. Without `models`, imported meshes are tested as boxes. The ray goes
    // through anything in `passes`.
    static std::string Pick(const core::ProjectData& p, const ScenePoses& poses, const Ray& ray, ModelCache* models = nullptr,
                            const std::function<bool(const std::string&)>& passes = {});

    // Whether an object stands between the camera and `robot`, a point on the robot.
    static bool Hides(const core::Obstacle& o, const core::Rigid& pose, const glm::vec3& robot, const glm::vec3& eye);

    ModelCache& Models() noexcept { return models_; }

    OrbitCamera camera;
    // Starts by framing these instead of the robot.
    void StartWith(std::vector<std::string> ids) { first_ = std::move(ids); }
    // Starts from this view instead.
    void StartAt(const OrbitCamera& view) {
        camera = view;
        glide_.Stop();  // a move that still goes on would take it away again
        framed_ = true;
    }

private:
    void BeginScene(const core::ProjectData& p, uint64_t revision, int view = 0);
    void ShowGround(const core::ProjectData& p);
    void ShowGrid(const core::ProjectData& p);
    OrbitCamera WatchCamera(const core::ProjectData& p, const ScenePoses& start) const;
    void DrawScene(const core::ProjectData& p, const ScenePoses& poses, const std::vector<std::string>& selection);
    // Edit Mode: what a selected engine or sensor does, such as the angles of a hinge. `tried` is where `Try It` has it.
    void DrawGuide(const core::ProjectData& p, const ScenePoses& still, const Mount& m, float size, float tried);
    void PlaceIcons(const Editor& ed, const core::ProjectData& p, const ScenePoses& poses);
    void DrawIcons(const Editor& ed, const core::ProjectData& p);
    std::string IconUnder(ImVec2 mouse, const Editor& ed) const;
    // Slides an engine or sensor over the surface of its part, while its icon or shape is dragged.
    void DragMount(Editor& ed);
    void DrawShape(core::ProxyShape shape, const core::Vec3& half, const glm::mat4& model, const glm::vec4& color, bool translucent = false);
    Pen OurPen() { return {renderer_, box_, sphere_, cylinder_, cone_, camera.Eye()}; }
    void DrawAir(const core::ProjectData& p, const ScenePoses& poses);
    void DrawRays(const core::SensorReading& reading, float strength);
    void WireBox(const glm::mat4& model, const core::Vec3& half, const glm::vec4& color, bool on_top);
    // Draws model `node` (-1 = all). False when the file could not be loaded.
    bool DrawModel(const core::ProjectData& p, const std::string& relpath, int node, const glm::mat4& model);
    // Move/rotate/scale handles for the selection. True while the mouse is on or holding one.
    bool HandleGizmo(Editor& ed);
    // One set of handles for everything that is selected.
    bool HandleGroupGizmo(Editor& ed);
    // Shows the handles for `m` and changes it. True when it did.
    bool Manipulate(EditTool tool, glm::mat4& m);
    void HandleCamera(bool hovered);
    // The image of the scene, over the whole window.
    void ShowImage();
    // The invisible widget that takes the mouse. Returns the ray under it while hovered.
    std::optional<Ray> MouseRay(bool* clicked);
    void HandleDrop(Editor& ed, const std::optional<Ray>& ray);
    // The current view moved to frame `ids`, or the default view if there is nothing to frame.
    OrbitCamera FocusOn(const core::ProjectData& p, const ScenePoses& poses, const std::vector<std::string>& ids) const;
    OrbitCamera FocusOnOne(const core::ProjectData& p, const ScenePoses& poses, const std::string& id) const;

    struct GpuModel {
        std::shared_ptr<const GlbModel> source;
        std::vector<std::vector<MeshId>> meshes;  // [node][primitive]
        std::vector<TextureId> textures;
    };

    struct MountIcon {
        std::string id, name;
        ui::AssetIcon icon;
        ImVec4 color;
        ImVec2 at, foot;  // its middle, and what it belongs to
    };
    std::vector<MountIcon> icons_;
    struct PartHit {
        std::string id;  // empty = none
        SurfaceHit surface;
    };
    // The part a ray hits first, of those that are shown and `allowed`.
    PartHit PartUnder(const core::ProjectData& p, const Ray& ray, const std::function<bool(const std::string&)>& allowed = nullptr);
    void StartMountDrag(const core::ProjectData& p, const std::string& id);
    std::string dragged_mount_;
    struct { std::string part, parent, before; } mount_home_;  // where it was in the Hierarchy when the drag began
    uint64_t problems_revision_ = 0;

    struct GroupStart {
        std::string id;
        core::Rigid world;
        core::Vec3 scale;
    };
    core::Vec3 scale_start_{1, 1, 1};      // of the one thing that is selected, before its handles were dragged
    std::vector<GroupStart> group_start_;  // what is selected, before the handles were dragged
    glm::mat4 group_from_{1.0f}, group_to_{1.0f};

    SceneRenderer renderer_;
    BackdropBlur blur_;
    ModelCache models_;
    std::map<std::string, GpuModel> gpu_models_;
    MeshId box_, sphere_, cylinder_, cone_, terrain_ = 0, grid_ = 0;
    std::vector<float> terrain_cache_;
    core::GroundSize terrain_size_;
    core::LandscapeKind terrain_landscape_ = core::LandscapeKind::Flat;
    bool fine_grid_ = false;  // while the Terrain tool is picked
    uint64_t terrain_revision_ = 0;
    std::unique_ptr<ViewTool> tool_;  // nothing for the ones that use handles
    EditTool tool_kind_ = EditTool::Move;
    ImVec2 origin_{}, size_{};
    bool framed_ = false;
    std::vector<std::string> first_;  // see StartWith
    CameraGlide glide_;
    std::optional<core::Vec3> followed_;  // where the robot was last frame
    int drag_button_ = -1;
    int drag_view_ = -1;            // which of several views is dragged
    std::optional<glm::vec3> keep_visible_;  // objects between the camera and this are see-through
    glm::vec3 watch_start_{0.0f};   // where the shared camera expects the robot
};

}  // namespace boron::studio

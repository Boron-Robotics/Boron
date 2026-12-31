#pragma once

#include "studio/app_config.h"
#include "studio/autosave.h"
#include "studio/editor.h"
#include "studio/dock/panel_dock.h"
#include "studio/file_dialogs.h"
#include "studio/panels/blueprint_panel.h"
#include "studio/panels/brain_panel.h"
#include "studio/agent/app_requests.h"
#include "studio/agent/editor_access.h"
#include "studio/panels/chat_panel.h"
#include "studio/panels/connect_ai_panel.h"
#include "studio/panels/connect_apps_panel.h"
#include "studio/panels/compile_panel.h"
#include "studio/panels/export_brain_panel.h"
#include "studio/panels/train_panel.h"
#include "studio/panels/content_browser.h"
#include "studio/panels/device_panel.h"
#include "studio/panels/model_panel.h"
#include "studio/panels/component_help.h"
#include "studio/panels/settings_help.h"
#include "studio/panels/watch_view.h"
#include "studio/preview.h"
#include "studio/view/viewport.h"

#include <functional>
#include <string_view>

namespace boron::studio {

// The open-project screen: menu bar, mode pills, the active view and the status bar.
class StudioWorkspace {
public:
    enum class Exit : uint8_t { None, ToHub, Quit };

    StudioWorkspace(core::ProjectData project, AppConfigManager& config, const core::BuildInfo& info,
                    SDL_GPUDevice* device = nullptr);

    // `window` may be null in headless tests; native dialogs are then unavailable.
    void Render(SDL_Window* window, std::string_view gpu_driver);

    // Draws the 3D view queued by Render(). Call before the UI render pass.
    void RenderGpu(SDL_GPUCommandBuffer* cmd) { viewport_.RenderGpu(cmd); }

    // Leaves at once when there is nothing to save, otherwise asks first.
    void RequestExit(Exit target);
    Exit ExitRequested() const noexcept { return exit_; }
    // Writes the safety copy of unsaved changes when it is due. Render() does it too; call this while nothing is drawn.
    void KeepCopy(bool busy = false);
    Autosave& Copies() noexcept { return autosave_; }
    bool AskingToSave() const noexcept { return confirm_open_; }

    // Copies a 3D model into the project and shows it in the Content Browser. Nothing is added to the scene.
    // Says that the project was unpacked, and what to know about it.
    void GreetImported();
    void ImportModel(const std::filesystem::path& file);
    AddModelDialog& ModelDialog() noexcept { return model_dialog_; }

    ContentBrowser& Browser() noexcept { return browser_; }
    ChatPanel& Chat() noexcept { return chat_; }
    ConnectAiPanel& ConnectAi() noexcept { return connect_ai_; }
    ConnectAppsPanel& ConnectApps() noexcept { return connect_apps_; }
    // What another app asks for. Not while a frame is drawn.
    mcp::ToolReply RunForApp(const std::string& app, const agent::ToolCall& call) { return studio::RunForApp(app, call, access_, *book_, chat_.Talk()); }
    PanelDock& Panels() noexcept { return dock_; }
    // Opens the AI chat and starts typing in it, or closes it.
    void ToggleChat();
    PreviewSession& Preview() noexcept { return preview_; }
    BrainPanel& Brain() noexcept { return brain_; }
    BlueprintPanel& Blueprint() noexcept { return blueprint_; }
    CompilePanel& Compile() noexcept { return compile_; }
    ExportBrainPanel& ExportBrain() noexcept { return export_brain_; }

    TrainPanel& Train() noexcept { return train_; }
    WatchView& Watch() noexcept { return watch_; }
    DevicePanel& Device() noexcept { return device_; }
    void ShowSettings() noexcept { right_tab_ = 1; }
    SettingsHelp& Help() noexcept { return help_; }
    ComponentHelp& HelpOfComponents() noexcept { return component_help_; }

    // Keeps the camera, selection, collapsed rows and tabs for the next time this project is opened. Also
    // happens on every save.
    void RememberView();

    Viewport& View() noexcept { return viewport_; }
    void OpenExportModal();
    void OpenAbout() noexcept { about_open_ = true; }
    bool ExportModalOpen() const noexcept { return export_open_; }

    Editor& State() noexcept { return editor_; }

private:
    void RestoreView();

    enum DialogTag : int { kImportModel, kExportBrn, kExportMjz, kImportEnvironment, kImportRobot };

    void RenderMenuBar(SDL_Window* window, std::string_view gpu_driver);
    void RenderMenus(SDL_Window* window);
    void RenderEditMode();
    // Starts, runs or ends the preview to match the mode, and gives Edit Mode its camera back.
    void UpdatePreview();
    void RenderPreviewMode();
    void RenderTrainMode();
    void RenderPreviewHud(ImVec2 origin, float width);
    // The Hierarchy with the bar that resizes it, and the start of what is beside it. Returns how wide that is.
    float RenderLeft(ImVec2 area);
    void OpenChat();
    void RenderRight(float height, const std::function<void()>& body);
    void RenderInspector();
    void RenderViewport();
    void ExportBrn(SDL_Window* window);
    void BrowseForMjz(SDL_Window* window);
    void BrowseForModel(SDL_Window* window);
    void OpenPendingModel();
    void RenderStatusBar();
    void RenderConfirmExit();
    void RenderRecovery();
    void HandleShortcuts();
    void HandleDialogs();

    Editor editor_;
    AppConfigManager& config_;
    Autosave autosave_;
    core::BuildInfo info_;
    Viewport viewport_;
    PreviewSession preview_;
    BrainPanel brain_;
    OrbitCamera edit_camera_;  // to return to after a preview or after watching a training
    bool watching_ = false;    // the robots of a training
    FileDialogs dialogs_;
    AddModelDialog model_dialog_;
    bool asked_for_model_ = false;
    Exit exit_ = Exit::None;
    Exit pending_exit_ = Exit::None;
    bool confirm_open_ = false;
    bool export_open_ = false;
    bool trained_ = false;     // as the export window opened: there is a brain to export
    bool about_open_ = false;
    int right_tab_ = 0;  // 0 = Details, 1 = Settings
    ContentBrowser browser_;
    EditorAccess access_;
    ConnectAiPanel connect_ai_;
    ConnectAppsPanel connect_apps_;
    std::shared_ptr<ChangeBook> book_;  // of everything an AI changed, here or from another app
    ChatPanel chat_;
    PanelDock dock_;
    SDL_Window* window_ = nullptr;  // of the frame that is drawn, for the windows of the system
    BlueprintPanel blueprint_;
    CompilePanel compile_;
    ExportBrainPanel export_brain_;
    TrainPanel train_;
    WatchView watch_;
    DevicePanel device_;
    SettingsHelp help_;
    ComponentHelp component_help_;
    float hud_width_ = 400;
    float readout_width_ = 200;
    float hierarchy_width_;
    bool was_dirty_ = false;
};

}  // namespace boron::studio

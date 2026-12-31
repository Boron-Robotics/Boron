#include "studio/app_config.h"

#include "core/file_names.h"
#include "core/text.h"
#include "studio/agent/ai_connection.h"

#include <cmath>
#include <SDL3/SDL.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>

namespace boron::studio {

namespace {

int64_t CurrentUnixSeconds() {
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

}  // namespace

std::string RecentProjectEntry::RelativeTimeLabel() const {
    if (last_opened_unix <= 0) {
        return core::Word("time.unknown");
    }
    const int64_t diff = std::max<int64_t>(0, CurrentUnixSeconds() - last_opened_unix);
    if (diff < 60) {
        return core::Word("time.just_now");
    }
    if (diff < 3600) {
        const int64_t mins = diff / 60;
        return core::Say("time.minutes_ago", {{"count", mins}});
    }
    if (diff < 86400) {
        const int64_t hrs = diff / 3600;
        return core::Say("time.hours_ago", {{"count", hrs}});
    }
    const int64_t days = diff / 86400;
    if (days == 1) {
        return core::Word("time.yesterday");
    }
    return core::Say("time.days_ago", {{"count", days}});
}

namespace {

nlohmann::json ViewToJson(const ProjectView& v) {
    return {{"camera", {v.camera_target[0], v.camera_target[1], v.camera_target[2], v.camera_yaw, v.camera_pitch, v.camera_distance}},
            {"selected", v.selected}, {"collapsed", v.collapsed}, {"locked", v.locked}, {"blueprint", v.blueprint}, {"icons", v.icons}, {"settings", v.settings}};
}

// Nothing when it is damaged. The project then opens as if for the first time.
std::optional<ProjectView> ViewFromJson(const nlohmann::json& j) {
    try {
        const auto camera = j.at("camera").get<std::array<float, 6>>();
        for (const float f : camera) if (!std::isfinite(f)) return std::nullopt;
        if (camera[5] <= 0) return std::nullopt;
        ProjectView v;
        std::copy_n(camera.begin(), 3, v.camera_target.begin());
        v.camera_yaw = camera[3];
        v.camera_pitch = std::clamp(camera[4], -1.5f, 1.5f);
        v.camera_distance = std::clamp(camera[5], 0.2f, 800.0f);
        v.selected = j.at("selected").get<std::string>();
        v.collapsed = j.at("collapsed").get<std::vector<std::string>>();
        v.locked = j.value("locked", std::vector<std::string>());  // not in older files
        v.blueprint = j.at("blueprint").get<bool>();
        v.icons = j.value("icons", true);  // likewise
        v.settings = j.at("settings").get<bool>();
        return v;
    } catch (const nlohmann::json::exception&) {
        return std::nullopt;
    }
}

// Nothing for one that is damaged: the others are still listed.
std::optional<RecentProjectEntry> RecentFromJson(const nlohmann::json& j) {
    try {
        RecentProjectEntry entry;
        entry.name = j.value("name", "Untitled Bot");
        entry.project_dir = j.value("project_dir", "");
        entry.bot_summary = j.value("bot_summary", "1 Scene • Motor-Agnostic Rig");
        entry.made_from = core::ProjectOrigin::FromSaved(j.value("template_id", entry.made_from.Saved()));
        entry.algorithm = core::KindNamed<core::Algorithm>(j.value("rl_algo", "")).value_or(entry.algorithm);
        entry.parallel_forks = j.value("parallel_forks", 8u);
        entry.is_imported = j.value("is_imported", false);
        entry.last_opened_unix = j.value("last_opened_unix", int64_t{0});
        if (const auto view = j.find("view"); view != j.end()) entry.view = ViewFromJson(*view);
        if (entry.project_dir.empty()) return std::nullopt;
        return entry;
    } catch (const nlohmann::json::exception&) {
        return std::nullopt;
    }
}

nlohmann::json AccountsToJson(const agent::Accounts& a) {
    nlohmann::json connected = nlohmann::json::object();
    for (const auto& [id, account] : a.connected) {
        if (account.until_closed) continue;  // its key is gone the next time
        connected[id] = {{"model", account.model}, {"model_name", account.model_name}, {"key_end", account.key_end}};
    }
    return {{"provider", a.provider}, {"connected", std::move(connected)}};
}

agent::Accounts AccountsFromJson(const nlohmann::json& j) {
    agent::Accounts out;
    try {
        out.provider = j.at("provider").get<std::string>();
        for (const auto& [id, account] : j.at("connected").items()) {
            out.connected[id] = {.model = account.at("model").get<std::string>(), .model_name = account.at("model_name").get<std::string>(), .key_end = account.at("key_end").get<std::string>()};
        }
    } catch (const nlohmann::json::exception&) {
        return {};  // damaged: the user connects again
    }
    return out;
}

}  // namespace

AppConfigManager::AppConfigManager()
    : config_dir_(ResolveConfigDir()),
      config_file_path_(config_dir_ / "recent_projects.json"),
      default_projects_dir_(ResolveDefaultProjectsDir().string()),
      python_(config_dir_ / "temp", OwnPythonDir()),
      ai_(MakeConnector()) {
    ai_->OnChange([this] { Save(); });
}

std::filesystem::path AppConfigManager::OwnPythonDir() const {
#if defined(BORON_PLATFORM_WINDOWS)
    // The settings may follow the user to other computers. A gigabyte of programs should not.
    const char* fixed = std::getenv("BORON_CONFIG_DIR");
    if (const char* local = std::getenv("LOCALAPPDATA"); local && !(fixed && fixed[0])) return std::filesystem::path(local) / "Boron" / "python";
#endif
    return config_dir_ / "python";
}

std::filesystem::path AppConfigManager::ResolveConfigDir() {
    if (const char* override_dir = std::getenv("BORON_CONFIG_DIR");
        override_dir && override_dir[0] != '\0') {
        return std::filesystem::path(override_dir);
    }

    if (char* sdl_pref = SDL_GetPrefPath("Boron", "Boron")) {
        std::filesystem::path p(sdl_pref);
        SDL_free(sdl_pref);
        return p;
    }

#if defined(BORON_PLATFORM_WINDOWS)
    if (const char* appdata = std::getenv("APPDATA")) {
        return std::filesystem::path(appdata) / "Boron";
    }
#elif defined(BORON_PLATFORM_MACOS)
    if (const char* home = std::getenv("HOME")) {
        return std::filesystem::path(home) / "Library" / "Application Support" / "Boron";
    }
#else
    if (const char* xdg = std::getenv("XDG_CONFIG_HOME"); xdg && xdg[0] != '\0') {
        return std::filesystem::path(xdg) / "boron";
    }
    if (const char* home = std::getenv("HOME")) {
        return std::filesystem::path(home) / ".config" / "boron";
    }
#endif
    return std::filesystem::current_path() / ".boron_config";
}

std::filesystem::path AppConfigManager::ResolveDefaultProjectsDir() {
#if defined(BORON_PLATFORM_WINDOWS)
    if (const char* userprofile = std::getenv("USERPROFILE")) {
        return std::filesystem::path(userprofile) / "BoronProjects";
    }
#else
    if (const char* home = std::getenv("HOME")) {
        return std::filesystem::path(home) / "BoronProjects";
    }
#endif
    return std::filesystem::current_path() / "BoronProjects";
}

std::string AppConfigManager::NormalizePathString(const std::filesystem::path& p) {
    std::error_code ec;
    if (std::filesystem::exists(p, ec) && !ec) {
        const auto canon = std::filesystem::weakly_canonical(p, ec);
        if (!ec) {
            return canon.string();
        }
    }
    return p.lexically_normal().string();
}

bool AppConfigManager::Load() {
    std::error_code ec;
    if (!std::filesystem::exists(config_file_path_, ec) || ec) {
        return false;
    }

    std::ifstream in(config_file_path_);
    if (!in.is_open()) {
        return false;
    }

    nlohmann::json j;
    try {
        in >> j;
    } catch (...) {
        return false;
    }

    if (j.contains("default_projects_dir") && j["default_projects_dir"].is_string()) {
        const std::string dir = j["default_projects_dir"].get<std::string>();
        if (!dir.empty()) {
            default_projects_dir_ = dir;
        }
    }

    if (j.contains("custom_python_path") && j["custom_python_path"].is_string()) {
        python_.chosen = j["custom_python_path"].get<std::string>();
    }
    python_.added.clear();
    if (const auto it = j.find("python_paths"); it != j.end() && it->is_array()) {
        for (const auto& path : *it) if (path.is_string()) python_.added.push_back(path.get<std::string>());
    }

    if (j.contains("content_browser_height") && j["content_browser_height"].is_number()) {
        content_browser_height_ = std::clamp(j["content_browser_height"].get<float>(), 50.0f, 4000.0f);
    }

    if (const auto it = j.find("hierarchy_width"); it != j.end() && it->is_number()) hierarchy_width_ = std::clamp(it->get<float>(), 50.0f, 4000.0f);

    if (const auto it = j.find("side_panel_width"); it != j.end() && it->is_number()) side_panel_width_ = std::clamp(it->get<float>(), 50.0f, 4000.0f);

    toolbox_ = {};
    if (const auto it = j.find("toolbox"); it != j.end() && it->is_object()) {
        const auto flag = [&](const char* name, bool otherwise) { return it->contains(name) && it->at(name).is_boolean() ? it->at(name).get<bool>() : otherwise; };
        toolbox_.open = flag("open", true);
        toolbox_.snap.on = flag("snap", false);
        if (const auto steps = it->find("steps"); steps != it->end() && steps->is_array()) {
            for (size_t i = 0; i < std::min(steps->size(), toolbox_.snap.chosen.size()); ++i) {
                if (steps->at(i).is_number_integer()) toolbox_.snap.chosen[i] = std::clamp(steps->at(i).get<int>(), 0, 2);
            }
        }
    }

    panels_.clear();
    if (const auto it = j.find("panels"); it != j.end() && it->is_object()) {
        for (const auto& [id, panel] : it->items()) {
            if (!panel.is_object() || !panel.contains("place") || !panel["place"].is_number_unsigned() || !panel.contains("open") || !panel["open"].is_boolean()) continue;
            const unsigned place = panel["place"].get<unsigned>();
            if (place <= static_cast<unsigned>(DockPlace::Full)) panels_[id] = {static_cast<DockPlace>(place), panel["open"].get<bool>()};
        }
    }

    if (const auto it = j.find("autosave_seconds"); it != j.end() && it->is_number_integer()) {
        const int seconds = it->get<int>();
        if (std::find(kAutosaveChoices.begin(), kAutosaveChoices.end(), seconds) != kAutosaveChoices.end()) autosave_seconds_ = seconds;
    }

    if (j.contains("train_views") && j["train_views"].is_number_integer()) {
        const int count = j["train_views"].get<int>();
        if (count == 1 || count == 2 || count == 4 || count == 8) train_views_ = count;
    }

    const auto apps = j.find("other_apps");
    apps_wanted_ = apps != j.end() && apps->is_boolean() && apps->get<bool>();
    apps_.Open(apps_wanted_);

    if (const auto it = j.find("ai"); it != j.end()) ai_->Remember(AccountsFromJson(*it));

    recent_projects_.clear();
    if (j.contains("recent_projects") && j["recent_projects"].is_array()) {
        for (const auto& item : j["recent_projects"]) {
            if (auto entry = RecentFromJson(item)) recent_projects_.push_back(std::move(*entry));
        }
    }

    RefreshDiskStatus();
    return true;
}

bool AppConfigManager::Save() const {
    std::error_code ec;
    std::filesystem::create_directories(config_dir_, ec);

    nlohmann::json j;
    j["version"] = 1;
    j["default_projects_dir"] = default_projects_dir_;
    j["custom_python_path"] = python_.chosen;
    j["python_paths"] = python_.added;
    j["content_browser_height"] = content_browser_height_;
    j["hierarchy_width"] = hierarchy_width_;
    j["side_panel_width"] = side_panel_width_;
    j["toolbox"] = {{"open", toolbox_.open}, {"snap", toolbox_.snap.on}, {"steps", toolbox_.snap.chosen}};
    j["panels"] = nlohmann::json::object();
    for (const auto& [id, panel] : panels_) j["panels"][id] = {{"place", static_cast<unsigned>(panel.place)}, {"open", panel.open}};
    j["train_views"] = train_views_;
    j["autosave_seconds"] = autosave_seconds_;
    j["other_apps"] = apps_wanted_;
    j["ai"] = AccountsToJson(ai_->Known());

    nlohmann::json arr = nlohmann::json::array();
    for (const auto& item : recent_projects_) {
        arr.push_back({
            {"name", item.name},
            {"project_dir", item.project_dir},
            {"bot_summary", item.bot_summary},
            {"template_id", item.made_from.Saved()},
            {"rl_algo", core::NameOf(item.algorithm)},
            {"parallel_forks", item.parallel_forks},
            {"is_imported", item.is_imported},
            {"last_opened_unix", item.last_opened_unix},
        });
        if (item.view) arr.back()["view"] = ViewToJson(*item.view);
    }
    j["recent_projects"] = std::move(arr);

    std::ofstream out(config_file_path_, std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }
    out << j.dump(2) << "\n";
    return out.good();
}

void AppConfigManager::RefreshDiskStatus() {
    std::error_code ec;
    for (auto& entry : recent_projects_) {
        const std::filesystem::path dir(entry.project_dir);
        entry.exists_on_disk =
            std::filesystem::is_directory(dir, ec) && !ec &&
            std::filesystem::exists(dir / core::file_names::kProject, ec) && !ec;
    }
}

void AppConfigManager::TouchRecentProject(const core::ProjectData& p, bool is_imported) {
    const std::string norm_dir = NormalizePathString(std::filesystem::path(p.project_dir));

    bool preserved_imported = is_imported;
    std::optional<ProjectView> view = ViewOf(p.project_dir);
    for (const auto& existing : recent_projects_) {
        if (NormalizePathString(std::filesystem::path(existing.project_dir)) == norm_dir) {
            preserved_imported = preserved_imported || existing.is_imported;
        }
    }

    recent_projects_.erase(
        std::remove_if(
            recent_projects_.begin(),
            recent_projects_.end(),
            [&](const RecentProjectEntry& e) {
                return NormalizePathString(std::filesystem::path(e.project_dir)) == norm_dir;
            }),
        recent_projects_.end());

    RecentProjectEntry entry;
    entry.name = p.name;
    entry.project_dir = norm_dir;
    entry.bot_summary = p.RigSummaryLabel();
    entry.made_from = p.made_from;
    entry.algorithm = p.trainer.algo;
    entry.parallel_forks = std::max(1u, p.sim.parallel_instances);
    entry.is_imported = preserved_imported;
    entry.view = std::move(view);
    entry.last_opened_unix = CurrentUnixSeconds();
    entry.exists_on_disk = true;

    recent_projects_.insert(recent_projects_.begin(), std::move(entry));
    if (recent_projects_.size() > 30) {
        recent_projects_.resize(30);
    }

    RefreshDiskStatus();
    Save();
}

void AppConfigManager::SetProjectView(const std::string& project_dir, ProjectView view) {
    const std::string dir = NormalizePathString(project_dir);
    for (auto& e : recent_projects_) {
        if (NormalizePathString(e.project_dir) != dir) continue;
        if (e.view == view) return;
        e.view = std::move(view);
        Save();
        return;
    }
}

std::optional<ProjectView> AppConfigManager::ViewOf(const std::string& project_dir) const {
    const std::string dir = NormalizePathString(project_dir);
    for (const auto& e : recent_projects_) if (NormalizePathString(e.project_dir) == dir) return e.view;
    return std::nullopt;
}

void AppConfigManager::RenameRecentProject(const std::string& project_dir, const std::string& name) {
    const std::string norm_dir = NormalizePathString(std::filesystem::path(project_dir));
    for (auto& e : recent_projects_) {
        if (NormalizePathString(std::filesystem::path(e.project_dir)) == norm_dir) e.name = name;
    }
    Save();
}

void AppConfigManager::RemoveRecentProject(const std::string& project_dir) {
    const std::string norm_dir = NormalizePathString(std::filesystem::path(project_dir));
    recent_projects_.erase(
        std::remove_if(
            recent_projects_.begin(),
            recent_projects_.end(),
            [&](const RecentProjectEntry& e) {
                return e.project_dir == project_dir ||
                       NormalizePathString(std::filesystem::path(e.project_dir)) == norm_dir;
            }),
        recent_projects_.end());
    Save();
}

size_t AppConfigManager::PruneMissingRecentProjects() {
    RefreshDiskStatus();
    const size_t before = recent_projects_.size();
    recent_projects_.erase(
        std::remove_if(
            recent_projects_.begin(),
            recent_projects_.end(),
            [](const RecentProjectEntry& e) { return !e.exists_on_disk; }),
        recent_projects_.end());
    const size_t removed = before - recent_projects_.size();
    if (removed > 0) {
        Save();
    }
    return removed;
}

void AppConfigManager::SetDefaultProjectsDir(std::string dir) {
    default_projects_dir_ = std::move(dir);
    Save();
}

void AppConfigManager::SetContentBrowserHeight(float height) {
    if (height == content_browser_height_) return;
    content_browser_height_ = height;
    Save();
}

void AppConfigManager::SetHierarchyWidth(float width) {
    if (width == hierarchy_width_) return;
    hierarchy_width_ = width;
    Save();
}

void AppConfigManager::SetToolbox(const ToolboxState& toolbox) {
    if (toolbox == toolbox_) return;
    toolbox_ = toolbox;
    Save();
}

void AppConfigManager::SetSidePanelWidth(float width) {
    if (width == side_panel_width_) return;
    side_panel_width_ = width;
    Save();
}

std::optional<PanelPlace> AppConfigManager::PanelAt(std::string_view id) const {
    const auto it = panels_.find(id);
    return it == panels_.end() ? std::nullopt : std::optional(it->second);
}

void AppConfigManager::SetPanelAt(std::string_view id, PanelPlace place) {
    if (PanelAt(id) == place) return;
    panels_.insert_or_assign(std::string(id), place);
    Save();
}

void AppConfigManager::SetTrainViews(int count) {
    if (count == train_views_) return;
    train_views_ = count;
    Save();
}

void AppConfigManager::SetAutosaveSeconds(int seconds) {
    if (seconds == autosave_seconds_) return;
    autosave_seconds_ = seconds;
    Save();
}

bool AppConfigManager::AllowApps(bool allow) {
    if (!apps_.Open(allow)) return false;
    apps_wanted_ = allow;
    Save();
    return true;
}

void AppConfigManager::ChoosePython(const std::string& path) {
    python_.chosen = path;
    Save();
}

void AppConfigManager::UpdatePython() {
    if (python_.Update()) Save();
}

bool AppConfigManager::RemoveOwnPython() {
    const bool removed = python_.RemoveOwn(TrainingsDir());
    if (removed) Save();
    return removed;
}

void AppConfigManager::AddPython(const std::string& path, bool choose) {
    auto& added = python_.added;
    if (std::find(added.begin(), added.end(), path) == added.end()) added.push_back(path);
    if (choose) python_.chosen = path;
    Save();
    python_.Find();
}

}  // namespace boron::studio

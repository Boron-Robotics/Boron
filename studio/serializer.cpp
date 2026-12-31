#include "studio/serializer.h"

#include "core/file_names.h"
#include "core/project_files.h"
#include "core/scene_ops.h"
#include "starter_templates/starter_templates.h"
#include "studio/model_import.h"
#include "studio/package.h"

#include <SDL3/SDL_filesystem.h>

#include <algorithm>
#include <cctype>
#include <utility>

namespace boron::studio {

namespace {

// Beside the program, or in the resources of a macOS app.
std::filesystem::path StarterModelFile(std::string_view name) {
    const char* base = SDL_GetBasePath();
    return std::filesystem::path(reinterpret_cast<const char8_t*>(base ? base : "")) / "starter_models" / name;
}

}  // namespace

std::string SanitizeProjectFolderSlug(std::string_view raw_name) {
    std::string slug;
    slug.reserve(raw_name.size());

    bool prev_sep = false;
    for (unsigned char ch : raw_name) {
        if (std::isalnum(ch) || ch == '-' || ch == '_') {
            slug.push_back(static_cast<char>(ch));
            prev_sep = false;
        } else if (std::isspace(ch) || ch == '.') {
            if (!slug.empty() && !prev_sep) {
                slug.push_back('_');
                prev_sep = true;
            }
        }
    }

    while (!slug.empty() && slug.back() == '_') {
        slug.pop_back();
    }
    return slug;
}

bool CreateNewProjectOnDisk(
    const std::filesystem::path& project_dir,
    const std::string& display_name,
    core::ProjectTemplateKind template_kind,
    uint32_t recommended_instances,
    core::ProjectData& out_project,
    std::string& out_error) {
    std::error_code ec;
    if (std::filesystem::exists(project_dir / core::file_names::kProject, ec)) {
        out_error = "A project already exists at: " + project_dir.string();
        return false;
    }

    std::filesystem::create_directories(project_dir / core::file_names::kAssets, ec);
    if (ec) {
        out_error = "Could not create project directory: " + ec.message();
        return false;
    }
    std::filesystem::create_directories(project_dir / core::file_names::kCheckpoints, ec);

    core::ProjectData proj;
    proj.name = display_name.empty() ? project_dir.filename().string() : display_name;
    proj.project_dir = std::filesystem::weakly_canonical(project_dir, ec).string();
    if (proj.project_dir.empty()) {
        proj.project_dir = project_dir.string();
    }

    proj.sim.parallel_instances = std::max(1u, recommended_instances);
    proj.sim.ui_friendly_priority = true;
    proj.sim.physics_hz = 500;
    proj.sim.brain_hz = 50;
    proj.sim.max_episode_sec = 30.0f;

    starter_templates::Fill(template_kind, proj);
    if (const auto* starter = starter_templates::Find(template_kind); starter && starter->model) {
        const auto file = StarterModelFile(starter->model);
        std::string relpath;
        if (!std::filesystem::is_regular_file(file, ec)) {
            out_error = "A file of Boron is missing: " + file.string() + ". Please install Boron again.";
            return false;
        }
        if (!CopyIntoAssets(file, project_dir, relpath, out_error)) return false;
        starter_templates::ShowModel(proj, relpath);
    }

    if (!SaveProjectToDisk(proj, out_error)) {
        return false;
    }

    out_project = std::move(proj);
    return true;
}

bool SaveProjectToDisk(
    const core::ProjectData& project,
    std::string& out_error) {
    if (project.project_dir.empty()) {
        out_error = "Project directory is empty.";
        return false;
    }

    const std::filesystem::path dir(project.project_dir);
    std::error_code ec;
    std::filesystem::create_directories(dir / core::file_names::kAssets, ec);
    std::filesystem::create_directories(dir / core::file_names::kCheckpoints, ec);

    return core::WriteProjectFiles(project, dir, out_error);
}

bool LoadProjectFromDisk(
    const std::filesystem::path& dir_or_file,
    core::ProjectData& out_project,
    std::string& out_error) {
    std::error_code ec;
    std::filesystem::path project_dir = dir_or_file;
    std::filesystem::path json_path = dir_or_file;

    if (std::filesystem::is_directory(dir_or_file, ec) && !ec) {
        json_path = dir_or_file / core::file_names::kProject;
    } else {
        project_dir = dir_or_file.parent_path();
    }

    if (!std::filesystem::exists(json_path, ec) || ec) {
        out_error = "No project.json found in: " + project_dir.string();
        return false;
    }

    core::ProjectData proj;
    if (!core::ReadProjectFiles(json_path, proj, out_error)) {
        return false;
    }
    const auto canon = std::filesystem::weakly_canonical(project_dir, ec);
    proj.project_dir = (!ec && !canon.empty()) ? canon.string() : project_dir.string();

    UncenterMeshes(proj);
    out_project = std::move(proj);
    return true;
}

bool RenameProjectOnDisk(
    const std::filesystem::path& project_dir,
    std::string_view new_name,
    std::string& out_error) {
    const std::string name = core::TrimName(new_name);
    if (name.empty()) {
        out_error = "Please enter a project name.";
        return false;
    }
    core::ProjectData project;
    if (!LoadProjectFromDisk(project_dir, project, out_error)) {
        return false;
    }
    project.name = name;
    return SaveProjectToDisk(project, out_error);
}

}  // namespace boron::studio

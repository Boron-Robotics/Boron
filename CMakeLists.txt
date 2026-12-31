cmake_minimum_required(VERSION 3.24)

project(boron
    VERSION 0.1.0
    DESCRIPTION "Motor-Agnostic Robotics & Neural Network Training Studio"
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)
include(CTest)

# Platform detection
if(APPLE)
    enable_language(OBJC OBJCXX)
    set(BORON_PLATFORM_NAME "macOS")
    add_compile_definitions(BORON_PLATFORM_MACOS=1)
elseif(WIN32)
    set(BORON_PLATFORM_NAME "Windows")
    add_compile_definitions(BORON_PLATFORM_WINDOWS=1 NOMINMAX WIN32_LEAN_AND_MEAN)
    if(MSVC)
        # The source files are UTF-8, and some of the larger ones need more sections than an object file usually has.
        add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:/utf-8;/bigobj>")
        add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
    endif()
elseif(UNIX)
    set(BORON_PLATFORM_NAME "Linux")
    add_compile_definitions(BORON_PLATFORM_LINUX=1)
    # GCC also warns about fields that are left out on purpose, because they have a default.
    add_compile_options($<$<CXX_COMPILER_ID:GNU>:-Wno-missing-field-initializers>)
else()
    set(BORON_PLATFORM_NAME "Unknown")
endif()

message(STATUS "Boron v${PROJECT_VERSION} configuring for ${BORON_PLATFORM_NAME} (${CMAKE_SYSTEM_PROCESSOR})")

# ------------------------------------------------------------------------------
# Dependency 1: nlohmann/json (Header-only JSON for core & studio serialization)
# ------------------------------------------------------------------------------
set(JSON_BuildTests OFF CACHE INTERNAL "")
set(JSON_Install OFF CACHE INTERNAL "")

FetchContent_Declare(
    nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(nlohmann_json)

# ------------------------------------------------------------------------------
# Dependency 2: SDL3 (Static build — Metal on macOS, Vulkan on Linux/Windows)
# ------------------------------------------------------------------------------
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_AUDIO OFF CACHE BOOL "" FORCE)
set(SDL_CAMERA OFF CACHE BOOL "" FORCE)
set(SDL_HAPTIC OFF CACHE BOOL "" FORCE)
set(SDL_JOYSTICK OFF CACHE BOOL "" FORCE)
set(SDL_SENSOR OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    SDL3
    URL https://github.com/libsdl-org/SDL/releases/download/release-3.2.8/SDL3-3.2.8.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(SDL3)

# ------------------------------------------------------------------------------
# Dependency 3: Dear ImGui (docking branch — split into pure CPU core & SDL_GPU backend)
# ------------------------------------------------------------------------------
FetchContent_Declare(
    imgui
    URL https://github.com/ocornut/imgui/archive/refs/tags/v1.91.9b-docking.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(imgui)

add_library(imgui_core STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_demo.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
)

target_include_directories(imgui_core
    PUBLIC
        ${imgui_SOURCE_DIR}
)

add_library(imgui_sdl3_gpu STATIC
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdlgpu3.cpp
)

target_include_directories(imgui_sdl3_gpu
    PUBLIC
        ${imgui_SOURCE_DIR}/backends
)

target_link_libraries(imgui_sdl3_gpu
    PUBLIC
        imgui_core
        SDL3::SDL3-static
)

# ------------------------------------------------------------------------------
# Dependency 4: miniz (.brn packages)
# ------------------------------------------------------------------------------
FetchContent_Declare(
    miniz
    URL https://github.com/richgel999/miniz/releases/download/3.0.2/miniz-3.0.2.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(miniz)
add_library(miniz_lib STATIC ${miniz_SOURCE_DIR}/miniz.c)
target_include_directories(miniz_lib SYSTEM PUBLIC ${miniz_SOURCE_DIR})

# ------------------------------------------------------------------------------
# Dependency 5: GLM (3D view math)
# ------------------------------------------------------------------------------
FetchContent_Declare(
    glm
    URL https://github.com/g-truc/glm/archive/refs/tags/1.0.1.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(glm)

# ------------------------------------------------------------------------------
# Dependency 6: tinygltf (.glb models) and ImGuizmo (move/rotate/scale handles)
# ------------------------------------------------------------------------------
FetchContent_Declare(
    tinygltf
    URL https://github.com/syoyo/tinygltf/archive/refs/tags/v2.9.7.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR none  # headers only; skip its own CMake targets
)
FetchContent_Declare(
    imguizmo
    URL https://github.com/CedricGuillemet/ImGuizmo/archive/5b473bc30438dc128520b90b688745bca85c4a91.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR none
)
FetchContent_MakeAvailable(tinygltf imguizmo)
add_library(tinygltf_headers INTERFACE)
target_include_directories(tinygltf_headers SYSTEM INTERFACE ${tinygltf_SOURCE_DIR})
add_library(imguizmo_lib STATIC ${imguizmo_SOURCE_DIR}/src/ImGuizmo.cpp)
target_include_directories(imguizmo_lib SYSTEM PUBLIC ${imguizmo_SOURCE_DIR}/src)
target_link_libraries(imguizmo_lib PUBLIC imgui_core)

# ------------------------------------------------------------------------------
# Dependency 7: NanoSVG (reads the Tabler icons in assets/icons)
# ------------------------------------------------------------------------------
FetchContent_Declare(
    nanosvg
    URL https://github.com/memononen/nanosvg/archive/239e102ec2c691f2902e20ace2ed36ee4a35cfe6.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR none
)
FetchContent_MakeAvailable(nanosvg)
file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/nanosvg_impl.c @ONLY CONTENT
    "#include <stdio.h>\n#include <string.h>\n#include <math.h>\n#define NANOSVG_IMPLEMENTATION\n#include <nanosvg.h>\n#define NANOSVGRAST_IMPLEMENTATION\n#include <nanosvgrast.h>\n")
add_library(nanosvg_lib STATIC ${CMAKE_CURRENT_BINARY_DIR}/nanosvg_impl.c)
target_include_directories(nanosvg_lib SYSTEM PUBLIC ${nanosvg_SOURCE_DIR}/src)

# The icons are built into the program, so there are no files to ship or find at run time.
file(GLOB BORON_ICONS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/*.svg)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${BORON_ICONS})
set(icon_data "#pragma once\n#include <string_view>\nstruct IconFile { std::string_view name, svg; };\ninline constexpr IconFile kIconFiles[] = {\n")
foreach(icon ${BORON_ICONS})
    get_filename_component(icon_name ${icon} NAME_WE)
    file(READ ${icon} icon_svg)
    string(APPEND icon_data "{\"${icon_name}\", R\"svg(${icon_svg})svg\"},\n")
endforeach()
string(APPEND icon_data "};\n")
file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/generated/icon_data.h CONTENT "${icon_data}" @ONLY)

# A file as C++ text. In pieces, because some compilers limit how long one text may be.
function(boron_text out_text file)
    set(text "")
    if(file)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${file})
        file(READ ${file} text)
    endif()
    string(LENGTH "${text}" left)
    set(out "\"\"")
    set(at 0)
    while(at LESS left)
        string(SUBSTRING "${text}" ${at} 8000 piece)
        string(APPEND out "\nR\"text(${piece})text\"")
        math(EXPR at "${at} + 8000")
    endwhile()
    set(${out_text} "${out}" PARENT_SCOPE)
endfunction()

# Files that are built in in the same way.
function(boron_embed header name file)
    boron_text(text "${file}")
    file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/generated/${header} CONTENT "#pragma once\ninline constexpr char ${name}[] = ${text};\n" @ONLY)
endfunction()

# What the help says (core/help.h): about settings, and about each kind of engine and sensor.
boron_embed(settings_help_data.h kSettingsHelp ${CMAKE_CURRENT_SOURCE_DIR}/assets/help/settings.json)
set(help_data "#pragma once\n#include <string_view>\nstruct ComponentHelpFile { std::string_view folder, name, text; };\ninline constexpr ComponentHelpFile kComponentHelp[] = {\n")
foreach(folder engines sensors)
    file(GLOB help_files CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/assets/help/${folder}/*.json)
    foreach(help_file ${help_files})
        get_filename_component(help_name ${help_file} NAME_WE)
        boron_text(help_text ${help_file})
        string(APPEND help_data "{\"${folder}\", \"${help_name}\", ${help_text}},\n")
    endforeach()
endforeach()
file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/generated/component_help_data.h CONTENT "${help_data}};\n" @ONLY)

# What the app says (core/text.h).
boron_embed(text_data.h kTexts ${CMAKE_CURRENT_SOURCE_DIR}/assets/text/en.json)
# What learns during a training. Runs in the user's Python (core/learner.h).
boron_embed(learner_data.h kLearnerCode ${CMAKE_CURRENT_SOURCE_DIR}/trainer/learner.py)
# How it replaces and removes files on each system.
boron_embed(system_files_data.h kSystemFilesCode ${CMAKE_CURRENT_SOURCE_DIR}/trainer/system_files.py)
# What lets a trained network drive (core/brain.h).
boron_embed(brain_data.h kBrainCode ${CMAKE_CURRENT_SOURCE_DIR}/trainer/brain.py)
# What exports it, and the example that comes with it (core/brain_export.h).
boron_embed(export_data.h kExportCode ${CMAKE_CURRENT_SOURCE_DIR}/trainer/export_brain.py)
boron_embed(run_brain_data.h kRunBrainCode ${CMAKE_CURRENT_SOURCE_DIR}/trainer/run_brain.py)

# The logo in the app, and the icon of its window on Linux.
boron_embed(logo_data.h kLogoSvg ${CMAKE_CURRENT_SOURCE_DIR}/assets/brand/boron-logo-pack/svg/boron-mark-white-transparent.svg)
boron_embed(app_icon_data.h kAppIconSvg ${CMAKE_CURRENT_SOURCE_DIR}/assets/brand/app/boron.svg)

# ------------------------------------------------------------------------------
# uv sets up Boron's own Python (core/own_python.h). It is copied next to the programs. The list of packages
# belongs to the system: made with
#   uv pip compile --python-version 3.13 --python-platform <system> [--torch-backend cpu] --generate-hashes --only-binary :all:
# ------------------------------------------------------------------------------
set(uv_version 0.14.0)
string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" processor)
if(APPLE AND CMAKE_OSX_ARCHITECTURES)
    set(processor "${CMAKE_OSX_ARCHITECTURES}")
endif()
set(own_python "")
if(APPLE AND processor STREQUAL "arm64")
    set(own_python macos-arm64)
    set(uv_file uv-aarch64-apple-darwin.tar.gz)
    set(uv_hash 9f29a3f22aff771cb5695eb5e3f77e359177e6d09ea0278b0aa3928ec6b63fb1)
elseif(WIN32 AND processor MATCHES "^(amd64|x86_64)$")
    set(own_python windows-x64)
    set(uv_file uv-x86_64-pc-windows-msvc.zip)
    set(uv_hash 4599e5fcab7f4eb1c1524c2ead0a95f825971b5d32015cdc22477193b4b7e27f)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND processor MATCHES "^(amd64|x86_64)$")
    set(own_python linux-x64)
    set(uv_file uv-x86_64-unknown-linux-gnu.tar.gz)
    set(uv_hash 5ef099434875a9c9178db4c6d058b829f9b0619aaf9258ee38dec848acc216b9)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND processor MATCHES "^(aarch64|arm64)$")
    set(own_python linux-arm64)
    set(uv_file uv-aarch64-unknown-linux-gnu.tar.gz)
    set(uv_hash 8c02faed8eca1fba99194a9ee56c4795ff78d894bb28559cc2898257d7a88fef)
endif()
if(own_python)
    FetchContent_Declare(uv
        URL https://github.com/astral-sh/uv/releases/download/${uv_version}/${uv_file}
        URL_HASH SHA256=${uv_hash}
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(uv)
    boron_embed(own_python_data.h kOwnPythonPackages ${CMAKE_CURRENT_SOURCE_DIR}/assets/python/${own_python}.txt)
else()
    boron_embed(own_python_data.h kOwnPythonPackages "")
endif()

# ------------------------------------------------------------------------------
# Dependency 8: imgui-node-editor (NN Blueprint canvas). 0.10.0 before its release: 0.9.x opens
# dropdowns in the wrong place and cannot set the zoom.
# ------------------------------------------------------------------------------
FetchContent_Declare(
    imgui_node_editor
    URL https://github.com/thedmd/imgui-node-editor/archive/27bcacec350a37db43e3afb8d37223237912577c.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR none
)
FetchContent_MakeAvailable(imgui_node_editor)
add_library(node_editor_lib STATIC
    ${imgui_node_editor_SOURCE_DIR}/crude_json.cpp
    ${imgui_node_editor_SOURCE_DIR}/imgui_canvas.cpp
    ${imgui_node_editor_SOURCE_DIR}/imgui_node_editor.cpp
    ${imgui_node_editor_SOURCE_DIR}/imgui_node_editor_api.cpp
)
target_include_directories(node_editor_lib SYSTEM PUBLIC ${imgui_node_editor_SOURCE_DIR})
target_link_libraries(node_editor_lib PUBLIC imgui_core)

# ------------------------------------------------------------------------------
# Dependency 9: MuJoCo (physics). The official prebuilt library: building it takes minutes.
# ------------------------------------------------------------------------------
set(MUJOCO_VERSION 4.2.0)
set(MUJOCO_URL https://github.com/google-deepmind/mujoco/releases/download/${MUJOCO_VERSION}/mujoco-${MUJOCO_VERSION})
add_library(mujoco SHARED IMPORTED GLOBAL)
if(APPLE)
    # Released as a disk image, which FetchContent cannot unpack.
    if(NOT CMAKE_SYSTEM_PROCESSOR STREQUAL "arm64")
        message(FATAL_ERROR "MuJoCo ${MUJOCO_VERSION} has no prebuilt library for Intel Macs")
    endif()
    set(MUJOCO_DIR ${CMAKE_BINARY_DIR}/_deps/mujoco-${MUJOCO_VERSION})
    if(NOT EXISTS ${MUJOCO_DIR}/mujoco.framework)
        set(dmg ${CMAKE_BINARY_DIR}/_deps/mujoco-${MUJOCO_VERSION}.dmg)
        file(DOWNLOAD ${MUJOCO_URL}-macos-arm64.dmg ${dmg}
             EXPECTED_HASH SHA256=88957351b58ed052e06d1c905083f745796ea2b61119800ff3b32c311047f5bf)
        set(mount ${CMAKE_BINARY_DIR}/_deps/mujoco-mount)
        file(MAKE_DIRECTORY ${mount} ${MUJOCO_DIR})
        execute_process(COMMAND hdiutil attach ${dmg} -nobrowse -readonly -mountpoint ${mount}
                        OUTPUT_QUIET COMMAND_ERROR_IS_FATAL ANY)
        execute_process(COMMAND ditto ${mount}/mujoco.framework ${MUJOCO_DIR}/mujoco.framework RESULT_VARIABLE copied)
        execute_process(COMMAND hdiutil detach ${mount} OUTPUT_QUIET)
        if(NOT copied EQUAL 0)
            file(REMOVE_RECURSE ${MUJOCO_DIR}/mujoco.framework)
            message(FATAL_ERROR "Could not unpack MuJoCo")
        endif()
    endif()
    set_target_properties(mujoco PROPERTIES
        IMPORTED_LOCATION ${MUJOCO_DIR}/mujoco.framework/Versions/A/libmujoco.${MUJOCO_VERSION}.dylib
        INTERFACE_COMPILE_OPTIONS "-iframework${MUJOCO_DIR}")
else()
    if(WIN32)
        set(mujoco_file windows-x86_64.zip)
        set(mujoco_hash 3e423ba77687a34cdca54d25db443542708c746a46373e7e0673006c699872ff)
    elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
        set(mujoco_file linux-aarch64.tar.gz)
        set(mujoco_hash 0c4d33b02f9089bfa3b935b5801e53fedd5907aed27a776e8ace91b0f8c18db8)
    else()
        set(mujoco_file linux-x86_64.tar.gz)
        set(mujoco_hash dcee29be206ff8a6505e976c92276943eefc5b7dc74a5ff3cd2522ef03df3152)
    endif()
    FetchContent_Declare(mujoco_prebuilt URL ${MUJOCO_URL}-${mujoco_file} URL_HASH SHA256=${mujoco_hash}
                         DOWNLOAD_EXTRACT_TIMESTAMP TRUE SOURCE_SUBDIR none)
    FetchContent_MakeAvailable(mujoco_prebuilt)
    target_include_directories(mujoco SYSTEM INTERFACE ${mujoco_prebuilt_SOURCE_DIR}/include)
    if(WIN32)
        set_target_properties(mujoco PROPERTIES
            IMPORTED_LOCATION ${mujoco_prebuilt_SOURCE_DIR}/bin/mujoco.dll
            IMPORTED_IMPLIB ${mujoco_prebuilt_SOURCE_DIR}/lib/mujoco.lib)
    else()
        set_target_properties(mujoco PROPERTIES IMPORTED_LOCATION ${mujoco_prebuilt_SOURCE_DIR}/lib/libmujoco.so)
    endif()
endif()

# ------------------------------------------------------------------------------
# Dependency 10: libcurl (requests to the internet). macOS and Linux have it. On Windows it is built with what Windows
# uses for encryption itself, and with nothing but HTTP.
# ------------------------------------------------------------------------------
if(WIN32)
    set(BUILD_CURL_EXE OFF CACHE BOOL "" FORCE)
    set(BUILD_LIBCURL_DOCS OFF CACHE BOOL "" FORCE)
    set(BUILD_MISC_DOCS OFF CACHE BOOL "" FORCE)
    set(ENABLE_CURL_MANUAL OFF CACHE BOOL "" FORCE)
    set(CURL_DISABLE_INSTALL ON CACHE BOOL "" FORCE)
    set(CURL_USE_SCHANNEL ON CACHE BOOL "" FORCE)
    set(CURL_USE_LIBPSL OFF CACHE BOOL "" FORCE)
    set(CURL_USE_LIBSSH2 OFF CACHE BOOL "" FORCE)
    set(CURL_ZLIB OFF CACHE STRING "" FORCE)
    set(CURL_BROTLI OFF CACHE STRING "" FORCE)
    set(CURL_ZSTD OFF CACHE STRING "" FORCE)
    set(USE_NGHTTP2 OFF CACHE BOOL "" FORCE)
    set(HTTP_ONLY ON CACHE BOOL "" FORCE)
    set(shared_before ${BUILD_SHARED_LIBS})
    set(testing_before ${BUILD_TESTING})
    set(BUILD_SHARED_LIBS OFF)
    set(BUILD_TESTING OFF)
    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)  # so that these two count inside it
    FetchContent_Declare(curl
        URL https://github.com/curl/curl/releases/download/curl-8_24_0/curl-8.24.0.tar.xz
        URL_HASH SHA256=fc2186817a3966cc99567da5d7284bcd5ed0538d654a634f666ebeeeebe4b174
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(curl)
    unset(CMAKE_POLICY_DEFAULT_CMP0077)
    set(BUILD_SHARED_LIBS ${shared_before})
    set(BUILD_TESTING ${testing_before})
else()
    find_package(CURL 7.85 REQUIRED)
endif()

# What the app says. On its own, because the interface needs it without the rest of the core.
add_library(boron_text STATIC core/text.cpp core/numbers.cpp)
target_include_directories(boron_text PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(boron_text PRIVATE nlohmann_json::nlohmann_json)

# ------------------------------------------------------------------------------
# Target 1: boron_core (Pure C++20 — ZERO SDL3, Metal, Vulkan, or ImGui deps)
# ------------------------------------------------------------------------------
find_package(Threads REQUIRED)
add_library(boron_core STATIC
    core/core_version.cpp
    core/scene_json.cpp
    core/scene_ops.cpp
    core/placing.cpp
    core/scaling.cpp
    core/play_area.cpp
    core/graph.cpp
    core/signals.cpp
    core/engine_control.cpp
    core/training_text.cpp
    core/help.cpp
    core/settings/names.cpp
    core/settings/setting.cpp
    core/settings/scene_settings.cpp
    core/settings/project_settings.cpp
    core/terrain/ground.cpp
    core/terrain/brush.cpp
    core/terrain/stamps.cpp
    core/terrain/brushes/raise.cpp
    core/terrain/brushes/smooth.cpp
    core/terrain/brushes/flatten.cpp
    core/terrain/brushes/roughen.cpp
    core/terrain/brushes/ramp.cpp
    core/terrain/brushes/stamp.cpp
    core/terrain/landscape.cpp
    core/terrain/landscapes/flat.cpp
    core/terrain/landscapes/meadow.cpp
    core/terrain/landscapes/desert.cpp
    core/terrain/landscapes/rocky.cpp
    core/terrain/landscapes/mountains.cpp
    core/terrain/landscapes/moon.cpp
    core/components/shapes.cpp
    core/components/trigger_kinds.cpp
    core/components/engine_kinds.cpp
    core/components/engines/thruster.cpp
    core/components/engines/hinge.cpp
    core/components/engines/piston.cpp
    core/components/sensor_kinds.cpp
    core/components/sensors/ray_fan.cpp
    core/components/sensors/sonar.cpp
    core/components/sensors/radar.cpp
    core/components/sensors/altimeter.cpp
    core/components/sensors/depth_grid.cpp
    core/components/sensors/tracker.cpp
    core/components/sensors/accelerometer.cpp
    core/scene_compiler.cpp
    core/simulation.cpp
    core/sensing.cpp
    core/finish.cpp
    core/surroundings.cpp
    core/air.cpp
    core/wind.cpp
    core/file_io.cpp
    core/project_files.cpp
    core/process.cpp
    core/thread_pool.cpp
    core/episode.cpp
    core/scoring.cpp
    core/way_map.cpp
    core/robot_pool.cpp
    core/training.cpp
    core/training_changes.cpp
    core/brain_connections.cpp
    core/touch_rules.cpp
    core/device.cpp
    core/speed_test.cpp
    core/training_check.cpp
    core/disk_check.cpp
    core/python_env.cpp
    core/torch_code.cpp
    core/own_python.cpp
    core/learner.cpp
    core/brain.cpp
    core/success_test.cpp
    core/brain_export.cpp
    core/progress.cpp
)

target_include_directories(boron_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
    PRIVATE
        ${CMAKE_CURRENT_BINARY_DIR}/generated
)

target_link_libraries(boron_core
    PUBLIC
        nlohmann_json::nlohmann_json
        boron_text
    PRIVATE
        mujoco
        Threads::Threads
)
if(APPLE)
    target_link_libraries(boron_core PRIVATE "-framework IOKit" "-framework CoreFoundation")
endif()

if(MSVC)
    target_compile_options(boron_core PRIVATE /W4)
else()
    target_compile_options(boron_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ------------------------------------------------------------------------------
# Requests to the internet, for any part of Boron. Uses none of the others.
# ------------------------------------------------------------------------------
add_library(boron_internet STATIC internet/request.cpp internet/client.cpp)
target_include_directories(boron_internet PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(boron_internet PRIVATE CURL::libcurl Threads::Threads)
if(MSVC)
    target_compile_options(boron_internet PRIVATE /W4)
else()
    target_compile_options(boron_internet PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ------------------------------------------------------------------------------
# Secrets such as keys, kept by the system. Uses no other part either. One file for each system.
# ------------------------------------------------------------------------------
add_library(boron_security STATIC security/memory_store.cpp)
target_include_directories(boron_security PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
if(APPLE)
    target_sources(boron_security PRIVATE security/mac_keychain.cpp)
    target_link_libraries(boron_security PRIVATE "-framework Security" "-framework CoreFoundation")
elseif(WIN32)
    target_sources(boron_security PRIVATE security/windows_credentials.cpp)
    target_link_libraries(boron_security PRIVATE advapi32)
else()
    target_sources(boron_security PRIVATE security/linux_secret_service.cpp)
    target_link_libraries(boron_security PRIVATE ${CMAKE_DL_LIBS})
endif()
if(MSVC)
    target_compile_options(boron_security PRIVATE /W4)
else()
    target_compile_options(boron_security PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ------------------------------------------------------------------------------
# A private line between two programs on this computer. Uses no other part either.
# ------------------------------------------------------------------------------
add_library(boron_local_link STATIC local_link/caller.cpp local_link/host.cpp local_link/line.cpp local_link/note.cpp)
target_include_directories(boron_local_link PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(boron_local_link PUBLIC Threads::Threads)
if(WIN32)
    target_sources(boron_local_link PRIVATE local_link/windows_system.cpp)
    target_link_libraries(boron_local_link PRIVATE ws2_32)
else()
    target_sources(boron_local_link PRIVATE local_link/unix_system.cpp)
endif()
if(MSVC)
    target_compile_options(boron_local_link PRIVATE /W4)
else()
    target_compile_options(boron_local_link PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ------------------------------------------------------------------------------
# What an AI can do in Boron. It sees the core and nothing of the studio, which connects it to the chat in studio/agent.
# ------------------------------------------------------------------------------
add_library(boron_tools STATIC
    agent/command.cpp
    agent/instructions.cpp
    agent/tool.cpp
    agent/tool_list.cpp
    agent/tool_runner.cpp
    agent/tool_schema.cpp
    agent/tools/things.cpp
    agent/tools/scene_tools.cpp
    agent/tools/world_tools.cpp
    agent/tools/settings_tools.cpp
    agent/tools/network_tools.cpp
    agent/tools/training_tools.cpp
    agent/tools/help_tools.cpp
)
target_link_libraries(boron_tools PUBLIC boron_core)

# The way to an AI with a key of its provider.
add_library(boron_agent STATIC
    agent/loop.cpp
    agent/connector/connector.cpp
    agent/connector/format_helpers.cpp
    agent/connector/key_ring.cpp
    agent/connector/providers.cpp
    agent/connector/formats/claude_format.cpp
    agent/connector/formats/gemini_format.cpp
    agent/connector/formats/responses_format.cpp
)
target_link_libraries(boron_agent PUBLIC boron_tools boron_internet boron_security)

# The way to an app such as Claude or Antigravity, which starts boron_mcp to reach the open Boron.
add_library(boron_mcp_parts STATIC mcp/door.cpp mcp/server.cpp)
target_link_libraries(boron_mcp_parts PUBLIC boron_tools boron_local_link)
add_executable(boron_mcp mcp/main.cpp)
target_link_libraries(boron_mcp PRIVATE boron_mcp_parts)
foreach(part boron_tools boron_agent boron_mcp_parts boron_mcp)
    if(MSVC)
        target_compile_options(${part} PRIVATE /W4)
    else()
        target_compile_options(${part} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()

# ------------------------------------------------------------------------------
# Target 2: studio_ui (Design Tokens, Typography & Reusable Component Library)
# Pure Dear ImGui — compiles & tests headlessly with zero GPU/Window dependency
# ------------------------------------------------------------------------------
add_library(studio_ui STATIC
    studio/ui/theme.cpp
    studio/ui/typography.cpp
    studio/ui/icons.cpp
    studio/ui/components.cpp
    studio/ui/glass.cpp
    studio/ui/chat.cpp
    studio/ui/prompt_field.cpp
    studio/ui/property_row.cpp
    studio/ui/rich_text.cpp
)

target_include_directories(studio_ui
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_include_directories(studio_ui PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)

target_link_libraries(studio_ui
    PUBLIC
        imgui_core
    PRIVATE
        boron_text
        nanosvg_lib
)

if(MSVC)
    target_compile_options(studio_ui PRIVATE /W4)
else()
    target_compile_options(studio_ui PRIVATE -Wall -Wextra -Wpedantic)
endif()

# The chat with an AI, and the dock that holds it and other panels.
set(BORON_CHAT_AND_DOCK
    studio/dock/panel_dock.cpp
    studio/agent/agent_view.cpp
    studio/agent/conversation.cpp
    studio/agent/ai_agent.cpp
    studio/agent/ai_connection.cpp
    studio/agent/app_requests.cpp
    studio/agent/change_book.cpp
    studio/agent/editor_access.cpp
    studio/agent/tool_agent.cpp
    studio/panels/chat_panel.cpp
    studio/panels/connect_ai_panel.cpp
    studio/panels/connect_apps_panel.cpp
)

# What the studio shows of every sensor, engine, trigger and shape. What they do is in core/components.
set(BORON_COMPONENT_LOOKS
    studio/components/assets.cpp
    studio/components/content_folders.cpp
    studio/components/setting_rows.cpp
    studio/components/shape_looks.cpp
    studio/components/trigger_looks.cpp
    studio/components/engine_looks.cpp
    studio/components/engines/thruster.cpp
    studio/components/engines/hinge.cpp
    studio/components/engines/piston.cpp
    studio/components/sensor_looks.cpp
    studio/components/sensors/ray_fan.cpp
    studio/components/sensors/sonar.cpp
    studio/components/sensors/radar.cpp
    studio/components/sensors/altimeter.cpp
    studio/components/sensors/depth_grid.cpp
    studio/components/sensors/tracker.cpp
    studio/components/sensors/accelerometer.cpp
)

# Shaping the ground in the 3D view. What the brushes do is in core/terrain.
set(BORON_TERRAIN_EDITOR
    studio/view/tools.cpp
    studio/view/toolbox.cpp
    studio/terrain/brush_looks.cpp
    studio/terrain/landscape_looks.cpp
    studio/terrain/terrain_tool.cpp
    studio/panels/terrain_panel.cpp
)

# What a new project can start with, one folder each.
set(BORON_STARTERS
    starter_templates/starter_templates.cpp
    starter_templates/build_helpers.cpp
    starter_templates/rc_plane/rc_plane.cpp
    starter_templates/rover_maze/rover_maze.cpp
    starter_templates/rocket_landing/rocket_landing.cpp
    starter_templates/walking_duck/walking_duck.cpp
    starter_templates/robot_arm/robot_arm.cpp
)
# Their 3D models and the licenses of those. They ship as files: StarterModelFile() in studio/serializer.cpp finds them.
set(BORON_STARTER_MODELS
    starter_templates/rocket_landing/rocket.glb
    starter_templates/walking_duck/duck.glb
    starter_templates/walking_duck/duck_LICENSE.txt
    starter_templates/robot_arm/arm.glb
    starter_templates/robot_arm/arm_LICENSE.txt
    starter_templates/robot_arm/arm_gripper_LICENSE.txt
)
list(TRANSFORM BORON_STARTER_MODELS PREPEND ${CMAKE_CURRENT_SOURCE_DIR}/)
function(boron_ship_starter_models target folder)
    set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS ${BORON_STARTER_MODELS})  # so that a changed one is copied
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory ${folder}
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${BORON_STARTER_MODELS} ${folder})
endfunction()

# ------------------------------------------------------------------------------
# Target 3: boron_studio (Native Desktop Studio Executable)
# ------------------------------------------------------------------------------
add_executable(boron_studio
    studio/main.cpp
    studio/app_config.cpp
    studio/serializer.cpp
    ${BORON_STARTERS}
    ${BORON_COMPONENT_LOOKS}
    ${BORON_CHAT_AND_DOCK}
    ${BORON_TERRAIN_EDITOR}
    studio/package.cpp
    studio/panels/welcome_panel.cpp
    studio/panels/export_panel.cpp
    studio/panels/hierarchy_panel.cpp
    studio/panels/scene_panels.cpp
    studio/panels/preview_panel.cpp
    studio/panels/brain_panel.cpp
    studio/panels/connect_brain_panel.cpp
    studio/panels/export_brain_panel.cpp
    studio/panels/blueprint_panel.cpp
    studio/panels/content_browser.cpp
    studio/panels/device_panel.cpp
    studio/panels/help_window.cpp
    studio/panels/component_help.cpp
    studio/panels/settings_help.cpp
    studio/panels/about_panel.cpp
    studio/panels/python_panel.cpp
    studio/panels/compile_panel.cpp
    studio/panels/train_panel.cpp
    studio/panels/training_look.cpp
    studio/panels/touch_rules_panel.cpp
    studio/panels/watch_view.cpp
    studio/panels/running_trainings.cpp
    studio/watch.cpp
    studio/python_setup.cpp
    studio/file_dialogs.cpp
    studio/play.cpp
    studio/editor.cpp
    studio/autosave.cpp
    studio/preview.cpp
    studio/workspace.cpp
    studio/glb_model.cpp
    studio/stl_model.cpp
    studio/model_convert.cpp
    studio/model_import.cpp
    studio/model_check.cpp
    studio/panels/model_panel.cpp
    studio/view/mesh.cpp
    studio/view/mounts.cpp
    studio/view/particles.cpp
    studio/view/pen.cpp
    studio/view/renderer.cpp
    studio/view/backdrop_blur.cpp
    studio/view/viewport.cpp
)

target_include_directories(boron_studio
    PRIVATE
        ${CMAKE_CURRENT_BINARY_DIR}/generated
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(boron_studio
    PRIVATE
        boron_agent
        boron_mcp_parts
        boron_core
        studio_ui
        miniz_lib
        glm::glm
        tinygltf_headers
        imguizmo_lib
        node_editor_lib
        imgui_sdl3_gpu
)

if(MSVC)
    target_compile_options(boron_studio PRIVATE /W4)
else()
    target_compile_options(boron_studio PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ------------------------------------------------------------------------------
# Target 4: boron_trainer (trains in the background; the studio starts it from its own folder)
# ------------------------------------------------------------------------------
add_executable(boron_trainer trainer/main.cpp)
target_link_libraries(boron_trainer PRIVATE boron_core)
if(MSVC)
    target_compile_options(boron_trainer PRIVATE /W4)
else()
    target_compile_options(boron_trainer PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_dependencies(boron_studio boron_trainer boron_mcp)

if(APPLE)
    boron_ship_starter_models(boron_studio $<TARGET_BUNDLE_CONTENT_DIR:boron_studio>/Resources/starter_models)
else()
    boron_ship_starter_models(boron_studio $<TARGET_FILE_DIR:boron_studio>/starter_models)
endif()

# The app icon (assets/brand/app).
if(APPLE)
    # Boron.app, with the other programs beside the studio in it.
    set(app_icon ${CMAKE_CURRENT_SOURCE_DIR}/assets/brand/app/boron.icns)
    target_sources(boron_studio PRIVATE ${app_icon})
    set_source_files_properties(${app_icon} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(boron_studio PROPERTIES
        MACOSX_BUNDLE TRUE
        OUTPUT_NAME Boron
        MACOSX_BUNDLE_BUNDLE_NAME Boron
        MACOSX_BUNDLE_GUI_IDENTIFIER io.github.boron-robotics.boron
        MACOSX_BUNDLE_ICON_FILE boron.icns
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
        MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
        MACOSX_BUNDLE_COPYRIGHT "Copyright (C) 2026 Ozan Honamlioglu. GPL-3.0-or-later.")
    set_target_properties(boron_trainer boron_mcp PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/Boron.app/Contents/MacOS)
    # So that ./boron_studio works in a terminal, as on the other systems. Not a link: started through one, the
    # app would not find its own folder.
    set(starter ${CMAKE_CURRENT_BINARY_DIR}/generated/boron_studio)
    file(WRITE ${starter} "#!/bin/sh\nexec \"$(dirname \"$0\")/Boron.app/Contents/MacOS/Boron\" \"$@\"\n")
    file(CHMOD ${starter} PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
    add_custom_command(TARGET boron_studio POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E rename ${CMAKE_CURRENT_BINARY_DIR}/generated/boron_studio.new ${CMAKE_CURRENT_BINARY_DIR}/boron_studio)
    add_custom_command(TARGET boron_studio PRE_LINK
        COMMAND ${CMAKE_COMMAND} -E copy ${starter} ${CMAKE_CURRENT_BINARY_DIR}/generated/boron_studio.new)
elseif(WIN32)
    set(app_icon ${CMAKE_CURRENT_SOURCE_DIR}/assets/brand/app/boron.ico)
    file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/generated/boron.rc CONTENT "1 ICON \"@app_icon@\"\n" @ONLY)
    set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/generated/boron.rc PROPERTIES OBJECT_DEPENDS ${app_icon})
    enable_language(RC)
    target_sources(boron_studio PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated/boron.rc)
endif()
if(own_python)
    add_custom_command(TARGET boron_studio POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${uv_SOURCE_DIR}/uv${CMAKE_EXECUTABLE_SUFFIX}
            ${CMAKE_CURRENT_SOURCE_DIR}/assets/python/LICENSE-uv.txt $<TARGET_FILE_DIR:boron_studio>)
endif()

# ------------------------------------------------------------------------------
# Target 5: boron_tests (C++20 doctest Unit + Headless UI Component Suite)
# ------------------------------------------------------------------------------
if(BUILD_TESTING)
    # doctest still asks for a CMake older than the ones that CMake 4 knows.
    set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
    FetchContent_Declare(
        doctest
        URL https://github.com/doctest/doctest/archive/refs/tags/v2.4.11.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(doctest)

    add_executable(boron_tests
        tests/test_main.cpp
        tests/test_tokens.cpp
        tests/test_ui_components.cpp
        tests/test_core_serializer.cpp
        tests/test_scene_package.cpp
        tests/test_welcome_panel.cpp
        tests/test_workspace.cpp
        tests/test_scene_ops.cpp
        tests/test_scene_groups.cpp
        tests/test_hierarchy.cpp
        tests/test_hidden.cpp
        tests/test_particles.cpp
        tests/test_placing.cpp
        tests/test_scaling.cpp
        tests/test_play_area.cpp
        tests/test_graph.cpp
        tests/test_physics.cpp
        tests/test_training.cpp
        tests/test_watching.cpp
        tests/test_brain.cpp
        tests/test_brain_connections.cpp
        tests/test_text.cpp
        tests/test_air.cpp
        tests/test_autosave.cpp
        tests/test_scoring.cpp
        tests/test_python.cpp
        tests/test_observation.cpp
        tests/test_view.cpp
        tests/test_toolbox.cpp
        tests/test_saved_names.cpp
        tests/test_models.cpp
        tests/test_limits.cpp
        tests/test_play.cpp
        tests/test_component_kinds.cpp
        tests/test_terrain.cpp
        tests/test_content_browser.cpp
        tests/test_dock.cpp
        tests/test_agent.cpp
        tests/test_help_tools.cpp
        tests/test_agent_tools.cpp
        tests/fake_server.cpp
        tests/test_internet.cpp
        tests/test_security.cpp
        tests/test_sensing.cpp
        tests/test_connector.cpp
        tests/test_connect_ai.cpp
        tests/test_world_tools.cpp
        tests/test_local_link.cpp
        tests/test_mcp.cpp
        tests/test_connect_apps.cpp
        tests/test_chat.cpp
        tests/test_rich_text.cpp
        tests/test_starters.cpp
        tests/test_way_map.cpp
        tests/test_settings.cpp
        tests/test_settings_help.cpp
        tests/test_component_help.cpp
        studio/app_config.cpp
        studio/serializer.cpp
        ${BORON_STARTERS}
    ${BORON_COMPONENT_LOOKS}
    ${BORON_CHAT_AND_DOCK}
    ${BORON_TERRAIN_EDITOR}
        studio/package.cpp
        studio/panels/welcome_panel.cpp
        studio/panels/export_panel.cpp
        studio/panels/hierarchy_panel.cpp
        studio/panels/scene_panels.cpp
        studio/panels/preview_panel.cpp
    studio/panels/brain_panel.cpp
    studio/panels/connect_brain_panel.cpp
    studio/panels/export_brain_panel.cpp
        studio/panels/blueprint_panel.cpp
        studio/panels/content_browser.cpp
        studio/panels/device_panel.cpp
        studio/panels/help_window.cpp
    studio/panels/component_help.cpp
    studio/panels/settings_help.cpp
        studio/panels/about_panel.cpp
        studio/panels/python_panel.cpp
        studio/panels/compile_panel.cpp
        studio/panels/train_panel.cpp
        studio/panels/training_look.cpp
        studio/panels/touch_rules_panel.cpp
        studio/panels/watch_view.cpp
        studio/panels/running_trainings.cpp
        studio/watch.cpp
        studio/python_setup.cpp
        studio/file_dialogs.cpp
    studio/play.cpp
        studio/editor.cpp
        studio/autosave.cpp
        studio/preview.cpp
        studio/workspace.cpp
        studio/glb_model.cpp
        studio/stl_model.cpp
        studio/model_convert.cpp
        studio/model_import.cpp
    studio/model_check.cpp
        studio/panels/model_panel.cpp
        studio/view/mesh.cpp
        studio/view/mounts.cpp
        studio/view/particles.cpp
    studio/view/pen.cpp
        studio/view/renderer.cpp
    studio/view/backdrop_blur.cpp
        studio/view/viewport.cpp
    )

    target_include_directories(boron_tests
        PRIVATE
            ${CMAKE_CURRENT_BINARY_DIR}/generated
            ${CMAKE_CURRENT_SOURCE_DIR}
    )

    target_link_libraries(boron_tests
        PRIVATE
            boron_agent
            boron_mcp_parts
            boron_core
            studio_ui
            miniz_lib
            glm::glm
            tinygltf_headers
            imguizmo_lib
            node_editor_lib
            SDL3::SDL3-static
            doctest::doctest
            $<$<PLATFORM_ID:Windows>:ws2_32>
    )

    target_compile_definitions(boron_tests PRIVATE DOCTEST_CONFIG_USE_STD_HEADERS)  # what it declares itself is not enough for MSVC
    if(MSVC)
        target_compile_options(boron_tests PRIVATE /W4)
    else()
        target_compile_options(boron_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_dependencies(boron_tests boron_trainer boron_mcp)
    boron_ship_starter_models(boron_tests $<TARGET_FILE_DIR:boron_tests>/starter_models)
    target_compile_definitions(boron_tests PRIVATE BORON_TRAINER="$<TARGET_FILE:boron_trainer>" BORON_MCP="$<TARGET_FILE:boron_mcp>" BORON_SOURCE="${CMAKE_CURRENT_SOURCE_DIR}" BORON_UV="${uv_SOURCE_DIR}/uv${CMAKE_EXECUTABLE_SUFFIX}")

    if(own_python AND APPLE)
        # The installer is inside Boron.app, and the tests look next to themselves.
        add_custom_command(TARGET boron_tests POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different ${uv_SOURCE_DIR}/uv $<TARGET_FILE_DIR:boron_tests>)
    endif()

    add_test(NAME boron_unit_and_ui_tests COMMAND boron_tests)
endif()

# Windows looks for DLLs next to the program, and uses UTF-8 only for programs that say so.
if(WIN32)
    foreach(program boron_studio boron_trainer boron_mcp boron_tests)
        if(TARGET ${program})
            target_sources(${program} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/assets/windows/boron.manifest)
            add_custom_command(TARGET ${program} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:mujoco> $<TARGET_FILE_DIR:${program}>)
        endif()
    endforeach()
endif()

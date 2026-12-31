#pragma once

// The names of the files and folders that Boron writes. Projects, trainings and packages made earlier have them too, so
// they never change. The scripts in trainer/ use some of them as well; a test compares both.
namespace boron::core::file_names {

// A project
inline constexpr const char* kProject = "project.json";
inline constexpr const char* kTerrain = "terrain.bin";
inline constexpr const char* kAssets = "assets";
inline constexpr const char* kCheckpoints = "checkpoints";  // one folder in it per training
inline constexpr const char* kExports = "exports";
inline constexpr const char* kCopy = "copy.json";           // next to an autosaved copy, once it is complete

// Ends of names
inline constexpr const char* kPackageEnd = ".brn";
inline constexpr const char* kMujocoEnd = ".mjz";
inline constexpr const char* kBrainEnd = ".pt";
inline constexpr const char* kEpisodeEnd = ".episode";
inline constexpr const char* kUnfinishedEnd = ".tmp";

// What a training leaves in its folder in kCheckpoints
inline constexpr const char* kBestBrain = "best.pt";
inline constexpr const char* kUpdateStart = "update_";         // "update_000120.pt"
inline constexpr const char* kBestUntilStart = "best_until_";  // the best one before the training went on with changes
inline constexpr const char* kScores = "scores.json";
inline constexpr const char* kProgress = "progress.csv";
inline constexpr const char* kTrained = "trained";             // the project it learned with
inline constexpr const char* kConnections = "connections.json";

// How Boron and a training in the background talk
inline constexpr const char* kOptions = "options.json";
inline constexpr const char* kStatus = "status.json";
inline constexpr const char* kCommand = "command.json";
inline constexpr const char* kWatch = "watch.json";
inline constexpr const char* kLock = "lock";

// What the scripts in trainer/ get and make
inline constexpr const char* kNetworkCode = "policy.py";
inline constexpr const char* kLearnerInput = "learner.json";
inline constexpr const char* kBrainInput = "brain.json";
inline constexpr const char* kExportInput = "export.json";
inline constexpr const char* kManifest = "io_manifest.json";

// Boron's own Python, once it is complete
inline constexpr const char* kReady = "ready.json";

}  // namespace boron::core::file_names

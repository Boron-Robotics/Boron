#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace boron::local_link {

// What a program that can be called leaves in a folder for as long as it can be. Only this user can read it.
struct Note {
    std::filesystem::path socket;
    std::string secret;  // whoever calls has to know it
};

bool WriteNote(const std::filesystem::path& file, const Note& note);
// All that are in the folder, also of programs that crashed.
struct FoundNote {
    std::filesystem::path file;
    Note note;
};
std::vector<FoundNote> NotesIn(const std::filesystem::path& folder);

std::string RandomText(size_t bytes);

}  // namespace boron::local_link

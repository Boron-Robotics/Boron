#include "local_link/note.h"

#include "local_link/system.h"

#include <fstream>
#include <random>

namespace boron::local_link {

namespace fs = std::filesystem;

bool WriteNote(const fs::path& file, const Note& note) {
    const auto path = note.socket.u8string();
    // Under another name first, so that nobody finds half of it.
    fs::path part = file;
    part += ".part";
    if (!WritePrivateFile(part, std::string(path.begin(), path.end()) + "\n" + note.secret + "\n")) return false;
    std::error_code ec;
    fs::rename(part, file, ec);
    return !ec;
}

std::vector<FoundNote> NotesIn(const fs::path& folder) {
    std::vector<FoundNote> out;
    std::error_code ec;
    for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
        if (it->path().extension() != ".note") continue;
        std::ifstream in(it->path(), std::ios::binary);
        std::string path, secret;
        if (!std::getline(in, path) || !std::getline(in, secret) || secret.empty()) continue;
        out.push_back({it->path(), {fs::path(std::u8string(path.begin(), path.end())), secret}});
    }
    return out;
}

std::string RandomText(size_t bytes) {
    static constexpr char kDigits[] = "0123456789abcdef";
    std::random_device random;  // from the system, not to be guessed
    std::string out;
    for (size_t i = 0; i < bytes; ++i) {
        const unsigned value = random();
        out += kDigits[value & 15];
        out += kDigits[value >> 4 & 15];
    }
    return out;
}

}  // namespace boron::local_link

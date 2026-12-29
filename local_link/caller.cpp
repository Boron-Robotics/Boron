#include "local_link/caller.h"

#include "local_link/note.h"

namespace boron::local_link {

using namespace std::chrono_literals;

Caller::State Caller::Connect() {
    const auto notes = NotesIn(folder_);
    if (line_) {
        (void)line_.Receive(0ms);  // closes it when the host is gone
        if (line_ && notes.size() == 1) return State::Fine;
        line_.Close();
    }
    Line found;
    for (const auto& [file, note] : notes) {
        Line line(Socket::Connect(note.socket));
        // Without line breaks, which end the secret.
        std::string name = name_.substr(0, 100);
        std::erase(name, '\n');
        if (!line || !line.Send(note.secret + "\n" + name) || !line.Receive(5s)) continue;
        if (found) return State::Several;
        found = std::move(line);
    }
    if (!found) return State::NobodyThere;
    line_ = std::move(found);
    return State::Fine;
}

Caller::Reply Caller::Ask(std::string_view text, std::chrono::milliseconds wait) {
    if (const State state = Connect(); state != State::Fine) return {state};
    if (!line_.Send(text)) return {State::Lost};
    if (auto answer = line_.Receive(wait)) return {State::Fine, std::move(*answer)};
    const bool gone = !line_;
    line_.Close();  // a late answer would look like the one to the next question
    return {gone ? State::Lost : State::NoAnswer};
}

}  // namespace boron::local_link

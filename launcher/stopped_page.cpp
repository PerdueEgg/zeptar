// "The game stopped" (stopped_page.h)
#include "stopped_page.h"

#include "process.h"
#include "window.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <ios>
#include <memory>

namespace launcher {
namespace {

constexpr std::size_t log_lines_shown = 12;
constexpr std::streamoff log_tail_bytes = 64 * 1024;

std::string log_folder(const GameStopped &stopped) {
    return stopped.log.empty() ? std::string() : utf8(path_of(stopped.log).parent_path());
}

std::string read_whole(const std::string &log) {
    std::ifstream file(path_of(log), std::ios::binary);
    return file ? std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()) : std::string();
}

// The log's last lines; "" when there is none
std::string log_end(const std::string &log) {
    if (log.empty())
        return {};
    std::ifstream file(path_of(log), std::ios::binary | std::ios::ate);
    if (!file)
        return {};
    const std::streamoff size = file.tellg();
    const std::streamoff start = std::max<std::streamoff>(0, size - log_tail_bytes);
    file.seekg(start);
    std::string tail(static_cast<std::size_t>(std::max<std::streamoff>(0, size - start)), '\0');
    if (!file.read(tail.data(), static_cast<std::streamsize>(tail.size())))
        return {};
    std::erase(tail, '\r');
    return last_lines(tail, log_lines_shown);
}

void show_pop_up(const GameStopped &stopped) {
    const std::string text = stopped_body(stopped) + "\n\n" + stopped.log;
    if (!SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, stopped_title(stopped).c_str(), text.c_str(), nullptr))
        std::fprintf(stderr, "[launcher] cannot tell the player the game stopped: %s\n", SDL_GetError());
}

} // namespace

std::string stopped_title(const GameStopped &stopped) {
    return stopped.kind == StopKind::crash ? "The game stopped" : "The game could not go on";
}

std::string stopped_body(const GameStopped &stopped) {
    const std::string where = stopped.log.empty() ? "" : " Its log is in:";
    if (stopped.kind == StopKind::crash)
        return "Zeptar ran into an error it could not recover from (" + stopped.how +
               "). Sending the log, with what you were doing, helps get this fixed." + where;
    return "Zeptar stopped with an error (" + stopped.how + "). The end of its log says why." + where;
}

void show_game_stopped(const GameStopped &stopped, const std::string &version_text) {
    std::fprintf(stderr, "[launcher] the game stopped: %s\n", stopped.how.c_str());
    std::unique_ptr<Window> window = Window::open("Zeptar");
    if (!window) {
        show_pop_up(stopped);
        return;
    }
    const std::string folder = log_folder(stopped);
    const std::string log = log_end(stopped.log);
    while (window->begin_frame()) {
        window->show_page("stopped.rml");
        window->set_text("title", stopped_title(stopped));
        window->set_text("body", stopped_body(stopped));
        window->set_text("folder", stopped.log);
        window->set_text("log", log);
        window->set_classes("log", log.empty() ? "log hidden" : "log");
        window->set_classes("open-folder", folder.empty() ? "button hidden" : "button");
        window->set_classes("copy-log", log.empty() ? "button hidden" : "button");
        window->set_text("version", version_text);
        if (window->take_action("open-folder"))
            open_folder(folder);
        if (window->take_action("copy-log")) {
            const std::string whole = read_whole(stopped.log);
            if (!SDL_SetClipboardText(whole.c_str()))
                std::fprintf(stderr, "[launcher] cannot copy the log: %s\n", SDL_GetError());
        }
        if (window->take_action("close"))
            return;
        window->end_frame();
    }
}

} // namespace launcher

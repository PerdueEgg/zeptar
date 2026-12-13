// The game's end, for "The game stopped" (docs/LAUNCHER.md). Zeptar writes no crash reports: its crash handler
// (port/platform/host.c) logs the exception or signal and a backtrace and exits with code 3. So the launcher decides
// from the exit code and the run's log, which it kept (zeptar.log): a crash (code 3, or a fault the handler did not
// catch), an error the game stopped on (any other code but 0: a disc it cannot open, a window or GPU that cannot
// start, which the game only prints), or nothing (a normal quit, or an end the player or the system asked for).
// Verdite1's game_stopped.h in shape. Main thread.
#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace launcher {

enum class StopKind { crash, error };

struct GameStopped {
    StopKind kind = StopKind::crash;
    std::string how; // how the process ended: "exit code 1", "exception 0xC0000005 (access violation)"
    std::string log; // the run's zeptar.log, "" when there is none
};

// The game's end to tell, from its exit code (process.h); nothing when it ended as it meant to
[[nodiscard]] std::optional<GameStopped> game_stopped(int exit_code, const std::string &log);

// How the process ended, in words: "exit code 1", "signal 11 (SIGSEGV)", "exception 0xC0000005 (access violation)"
[[nodiscard]] std::string describe_exit(int exit_code);

// The last `count` lines of `text`, joined by '\n'
[[nodiscard]] std::string last_lines(std::string_view text, std::size_t count);

} // namespace launcher

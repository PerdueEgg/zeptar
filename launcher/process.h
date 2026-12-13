// A program the launcher starts: the game (zeptar beside the launcher), one of its commands, or curl. Its standard
// output and error come back through one pipe. On Windows started with CREATE_NO_WINDOW, so the game (a console
// program) and curl open no console window behind the launcher's; elsewhere fork and exec. No SDL here, so the
// launcher's tests use it too. Any thread, one process per owner.
#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace launcher {

struct ProcessSpec {
    std::vector<std::string> argv;                        // argv[0] is the program's path (UTF-8)
    std::vector<std::pair<std::string, std::string>> env; // set on top of the launcher's own
    bool capture_output = true;                           // stdout and stderr into read(); else inherited
};

class Process {
public:
    // The program started; nothing, with why in `why`, when it could not be.
    static std::unique_ptr<Process> start(const ProcessSpec &spec, std::string &why);
    virtual ~Process() = default;

    // What it printed since the last call. `wait`: blocks until there is some or the output is closed. Empty with
    // `wait` once it has closed its output (it ended).
    virtual std::string read(bool wait) = 0;
    // Its exit code once it has ended, without waiting: as the system gives it (Windows: the process's exit code, an
    // NTSTATUS such as 0xC0000005 for a crash, read as a negative int; elsewhere the exit status, or minus the
    // signal's number when a signal ended it)
    virtual std::optional<int> exit_code() = 0;
    // Waits for it to end; its exit code
    virtual int wait() = 0;
    // Ends it now
    virtual void kill() = 0;
};

// The folder the launcher's program is in (the game is beside it)
std::filesystem::path program_folder();

// A path as UTF-8, and back
std::string utf8(const std::filesystem::path &path);
std::filesystem::path path_of(const std::string &utf8);

} // namespace launcher

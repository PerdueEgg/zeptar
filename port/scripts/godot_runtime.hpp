// Godot's engine as a library (libverdot), running one project's main loop script on a thread of its own. The caller waits
// while a call runs, and a call that takes too long is stopped. Knows nothing of mods or of the game.
#ifndef PORT_GODOT_RUNTIME_HPP
#define PORT_GODOT_RUNTIME_HPP

#include <port/scripts.h>

#include <filesystem>
#include <initializer_list>
#include <memory>
#include <span>
#include <string>

namespace port::scripts {

inline PortScriptsValue int_value(PortScriptsInt number) { return {PORT_SCRIPTS_INT, number, 0, nullptr, {}}; }
inline PortScriptsValue bool_value(bool yes) { return {PORT_SCRIPTS_BOOL, yes ? 1 : 0, 0, nullptr, {}}; }
inline PortScriptsValue text_value(const char *text) { return {PORT_SCRIPTS_TEXT, 0, 0, text, {}}; }

class GodotRuntime {
public:
    // A script called its host's function `name`: gives the result, or returns the problem. On Godot's thread, while the
    // caller of call() waits.
    using Ask = const char *(*)(const std::string &name, std::span<const PortScriptsValue> args, PortScriptsValue &result);

    struct Start {
        std::filesystem::path library, project;
        std::string main_script; // "res://...", extends SceneTree; its set_host(Callable) is called first
        Ask ask;
    };
    // Null with the reason in `problem`. Only one can be made in a run of the program.
    static std::unique_ptr<GodotRuntime> start(const Start &with, std::string &problem);
    ~GodotRuntime();

    struct Result {
        PortScriptsValue value; // when a text, `text` has it
        std::string text;
    };
    // A method of the main script's
    Result call(const char *method, std::initializer_list<PortScriptsValue> args) { return call(method, std::span(args.begin(), args.size())); }
    Result call(const char *method, std::span<const PortScriptsValue> args);
    // One frame of Godot's own (its timers and signals)
    void iterate();
    // A call runs now: whoever asks was reached from a script
    bool in_call() const;
    // (from `ask`) the call under way starts its time again, and one being stopped goes on
    void more_time();

private:
    struct Parts;
    explicit GodotRuntime(std::unique_ptr<Parts> parts);
    std::unique_ptr<Parts> parts_;
};

} // namespace port::scripts

#endif

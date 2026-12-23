#include "godot_runtime.hpp"

#include <pthread.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <functional>
#include <map>
#include <mutex>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#include <port/host.h>

#include "gdextension_interface.h"

namespace port::scripts {

namespace fs = std::filesystem;

namespace {

constexpr std::size_t kStackBytes = 16U << 20;    // (Godot's deepest is about 5.4 MB)
constexpr std::chrono::milliseconds kLook{100};   // how often the one who waits looks at the time
constexpr std::chrono::milliseconds kLongest{2000}; // a call that runs longer is stopped, at its next loop

// GDExtension's Variant: 24 bytes in this build, room for one with doubles
struct Variant {
    alignas(16) std::array<unsigned char, 40> bytes{};
};
struct StringName {
    void *opaque = nullptr;
};
struct GodotString {
    void *opaque = nullptr;
};

void *open_library(const fs::path &path, std::string &problem) {
#ifdef _WIN32
    void *library = LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if (library == nullptr) {
        problem = path.string() + " cannot be loaded (" + std::to_string(GetLastError()) + ")";
    }
#else
    void *library = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (library == nullptr) {
        problem = dlerror();
    }
#endif
    return library;
}

template <typename Function> Function symbol(void *library, const char *name) {
#ifdef _WIN32
    return reinterpret_cast<Function>(reinterpret_cast<void *>(GetProcAddress(static_cast<HMODULE>(library), name)));
#else
    return reinterpret_cast<Function>(dlsym(library, name));
#endif
}

} // namespace

struct GodotRuntime::Parts {
    // The library's functions
    void *library = nullptr;
    GDExtensionObjectPtr (*create)(int, char **, GDExtensionInitializationFunction) = nullptr;
    void (*destroy)(GDExtensionObjectPtr) = nullptr;
    void (*stop_scripts)(int) = nullptr; // (third_party/verdot/runtime/patches)
    void (*no_leak_reports)() = nullptr;
    GDExtensionInterfaceVariantCall variant_call = nullptr;
    GDExtensionInterfaceVariantDestroy destroy_variant = nullptr;
    GDExtensionInterfaceVariantGetType type_of = nullptr;
    GDExtensionInterfaceGetVariantFromTypeConstructor from_type = nullptr;
    GDExtensionInterfaceGetVariantToTypeConstructor to_type = nullptr;
    GDExtensionInterfaceVariantGetPtrDestructor destructor = nullptr;
    GDExtensionInterfaceStringNameNewWithLatin1Chars string_name = nullptr;
    GDExtensionInterfaceStringNewWithUtf8CharsAndLen2 string_new = nullptr;
    GDExtensionInterfaceStringToUtf8Chars string_utf8 = nullptr;
    GDExtensionInterfaceGlobalGetSingleton singleton = nullptr;
    GDExtensionInterfaceCallableCustomCreate2 callable_new = nullptr;

    Ask ask = nullptr;
    GDExtensionObjectPtr instance = nullptr;
    Variant loop; // the main script
    std::map<std::string, StringName> names;

    // Godot's thread and what it is given to do. `job` and `busy` are the lock's.
    pthread_t thread{};
    std::mutex lock;
    std::condition_variable changed;
    std::function<void()> job;
    bool busy = false, quit = false;
    std::atomic<bool> in_call{false};
    std::atomic<std::chrono::steady_clock::time_point> since{};

    bool open(const fs::path &path, std::string &problem);
    bool find_functions(GDExtensionInterfaceGetProcAddress proc);
    bool make(const Start &with, std::string &problem); // (Godot's thread)

    static void *run_thread(void *parts);
    enum class Limit : bool { none, longest };
    void on_thread(std::function<void()> what, Limit limit);

    // (all below: Godot's thread)
    const StringName *name_of(const char *name);
    Variant variant_of(const PortScriptsValue &value);
    PortScriptsValue value_of(GDExtensionConstVariantPtr variant, std::string &text);
    std::string text_of(GDExtensionConstVariantPtr variant);
    bool call_on(Variant &object, const char *method, std::span<const Variant> args, Variant &result);
    Variant object_variant(GDExtensionObjectPtr object);
    static void host_call(void *parts, const GDExtensionConstVariantPtr *args, GDExtensionInt count, GDExtensionVariantPtr result,
                          GDExtensionCallError *error);
};

namespace {

// What the library gives as it starts (it calls back with no pointer of ours; one runtime is made in a run)
struct Given {
    GDExtensionInterfaceGetProcAddress proc = nullptr;
    GDExtensionClassLibraryPtr token = nullptr;
};
Given given;

GDExtensionBool on_init(GDExtensionInterfaceGetProcAddress proc, GDExtensionClassLibraryPtr token, GDExtensionInitialization *init) {
    const auto nothing = [](void *, GDExtensionInitializationLevel) {};
    given = {proc, token};
    init->minimum_initialization_level = GDEXTENSION_INITIALIZATION_SCENE;
    init->initialize = nothing;
    init->deinitialize = nothing;
    return 1;
}

} // namespace

bool GodotRuntime::Parts::open(const fs::path &path, std::string &problem) {
    library = open_library(path, problem);
    if (library == nullptr) {
        return false;
    }
    create = symbol<decltype(create)>(library, "libgodot_create_godot_instance");
    destroy = symbol<decltype(destroy)>(library, "libgodot_destroy_godot_instance");
    stop_scripts = symbol<decltype(stop_scripts)>(library, "verdot_stop_scripts");
    no_leak_reports = symbol<decltype(no_leak_reports)>(library, "verdot_no_leak_reports");
    if (create == nullptr || destroy == nullptr || stop_scripts == nullptr || no_leak_reports == nullptr) {
        problem = path.string() + " is not Verdot's Godot";
        return false;
    }
    return true;
}

bool GodotRuntime::Parts::find_functions(GDExtensionInterfaceGetProcAddress proc) {
    bool all = true;
    const auto find = [proc, &all](auto &function, const char *name) {
        function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(proc(name));
        all = all && function != nullptr;
    };
    find(variant_call, "variant_call");
    find(destroy_variant, "variant_destroy");
    find(type_of, "variant_get_type");
    find(from_type, "get_variant_from_type_constructor");
    find(to_type, "get_variant_to_type_constructor");
    find(destructor, "variant_get_ptr_destructor");
    find(string_name, "string_name_new_with_latin1_chars");
    find(string_new, "string_new_with_utf8_chars_and_len2");
    find(string_utf8, "string_to_utf8_chars");
    find(singleton, "global_get_singleton");
    find(callable_new, "callable_custom_create2");
    return all;
}

// ---- The thread ---------------------------------------------------------------------------------------------------

void *GodotRuntime::Parts::run_thread(void *given_parts) {
    auto &parts = *static_cast<Parts *>(given_parts);
    std::unique_lock held(parts.lock);
    while (!parts.quit) {
        parts.changed.wait(held, [&parts] { return parts.busy || parts.quit; });
        if (parts.busy) {
            held.unlock();
            parts.job();
            held.lock();
            parts.busy = false;
            parts.changed.notify_all();
        }
    }
    return nullptr;
}

void GodotRuntime::Parts::on_thread(std::function<void()> what, Limit limit) {
    std::unique_lock held(lock);
    job = std::move(what);
    busy = true;
    since = std::chrono::steady_clock::now();
    in_call = true;
    changed.notify_all();
    auto stopped = std::chrono::steady_clock::time_point{};
    while (!changed.wait_for(held, kLook, [this] { return !busy; })) {
        const auto began = since.load();
        if (limit == Limit::longest && began != stopped && std::chrono::steady_clock::now() - began > kLongest) {
            port_log("[scripts] a script ran for %d s: stopped\n", static_cast<int>(kLongest.count() / 1000));
            stop_scripts(1);
            stopped = began;
        }
    }
    in_call = false;
    stop_scripts(0);
}

// ---- Values -------------------------------------------------------------------------------------------------------

const StringName *GodotRuntime::Parts::name_of(const char *name) {
    const auto [found, fresh] = names.try_emplace(name);
    if (fresh) {
        string_name(&found->second, name, 0);
    }
    return &found->second;
}

Variant GodotRuntime::Parts::variant_of(const PortScriptsValue &value) {
    Variant out; // (Nil is all 0)
    const auto make = [this, &out](GDExtensionVariantType type, const void *from) { from_type(type)(&out, const_cast<void *>(from)); };
    switch (value.type) {
    case PORT_SCRIPTS_BOOL: {
        const GDExtensionBool yes = value.number != 0 ? 1 : 0;
        make(GDEXTENSION_VARIANT_TYPE_BOOL, &yes);
        break;
    }
    case PORT_SCRIPTS_INT:
        make(GDEXTENSION_VARIANT_TYPE_INT, &value.number);
        break;
    case PORT_SCRIPTS_FLOAT:
        make(GDEXTENSION_VARIANT_TYPE_FLOAT, &value.real);
        break;
    case PORT_SCRIPTS_VECTOR:
        make(GDEXTENSION_VARIANT_TYPE_VECTOR3, value.vector);
        break;
    case PORT_SCRIPTS_TEXT: {
        const char *text = value.text != nullptr ? value.text : "";
        GodotString string;
        string_new(&string, text, static_cast<GDExtensionInt>(std::strlen(text)));
        make(GDEXTENSION_VARIANT_TYPE_STRING, &string);
        destructor(GDEXTENSION_VARIANT_TYPE_STRING)(&string);
        break;
    }
    case PORT_SCRIPTS_NIL:
        break;
    }
    return out;
}

std::string GodotRuntime::Parts::text_of(GDExtensionConstVariantPtr variant) {
    GodotString string;
    to_type(GDEXTENSION_VARIANT_TYPE_STRING)(&string, const_cast<GDExtensionVariantPtr>(variant));
    std::string text(static_cast<std::size_t>(string_utf8(&string, nullptr, 0)), '\0');
    string_utf8(&string, text.data(), static_cast<GDExtensionInt>(text.size()));
    destructor(GDEXTENSION_VARIANT_TYPE_STRING)(&string);
    return text;
}

PortScriptsValue GodotRuntime::Parts::value_of(GDExtensionConstVariantPtr variant, std::string &text) {
    PortScriptsValue out{};
    const auto take = [this, variant](GDExtensionVariantType type, void *to) { to_type(type)(to, const_cast<GDExtensionVariantPtr>(variant)); };
    switch (type_of(variant)) {
    case GDEXTENSION_VARIANT_TYPE_BOOL: {
        GDExtensionBool yes = 0;
        take(GDEXTENSION_VARIANT_TYPE_BOOL, &yes);
        return bool_value(yes != 0);
    }
    case GDEXTENSION_VARIANT_TYPE_INT:
        out.type = PORT_SCRIPTS_INT;
        take(GDEXTENSION_VARIANT_TYPE_INT, &out.number);
        break;
    case GDEXTENSION_VARIANT_TYPE_FLOAT:
        out.type = PORT_SCRIPTS_FLOAT;
        take(GDEXTENSION_VARIANT_TYPE_FLOAT, &out.real);
        break;
    case GDEXTENSION_VARIANT_TYPE_VECTOR3:
        out.type = PORT_SCRIPTS_VECTOR;
        take(GDEXTENSION_VARIANT_TYPE_VECTOR3, out.vector); // (Godot's real_t: float in libverdot)
        break;
    case GDEXTENSION_VARIANT_TYPE_STRING:
    case GDEXTENSION_VARIANT_TYPE_STRING_NAME:
        text = text_of(variant);
        return text_value(text.c_str());
    default: // (anything else is nothing to the game)
        break;
    }
    return out;
}

bool GodotRuntime::Parts::call_on(Variant &object, const char *method, std::span<const Variant> args, Variant &result) {
    std::vector<GDExtensionConstVariantPtr> pointers;
    std::ranges::transform(args, std::back_inserter(pointers), [](const Variant &arg) { return &arg; });
    GDExtensionCallError error{};
    variant_call(&object, name_of(method), pointers.data(), static_cast<GDExtensionInt>(pointers.size()), &result, &error);
    return error.error == GDEXTENSION_CALL_OK;
}

Variant GodotRuntime::Parts::object_variant(GDExtensionObjectPtr object) {
    Variant out;
    from_type(GDEXTENSION_VARIANT_TYPE_OBJECT)(&out, static_cast<void *>(&object));
    return out;
}

// host.call("name", args...)
void GodotRuntime::Parts::host_call(void *given_parts, const GDExtensionConstVariantPtr *args, GDExtensionInt count,
                                    GDExtensionVariantPtr result, GDExtensionCallError *error) {
    constexpr std::size_t kMostArgs = 8;
    auto &parts = *static_cast<Parts *>(given_parts);
    *error = GDExtensionCallError{GDEXTENSION_CALL_OK, 0, 0}; // (Godot leaves it as it was)
    if (count < 1 || static_cast<std::size_t>(count) > kMostArgs + 1) {
        error->error = GDEXTENSION_CALL_ERROR_TOO_MANY_ARGUMENTS;
        return;
    }
    const std::string name = parts.text_of(args[0]);
    std::array<std::string, kMostArgs> texts;
    std::array<PortScriptsValue, kMostArgs> values{};
    const std::size_t given_count = static_cast<std::size_t>(count) - 1;
    for (std::size_t i = 0; i < given_count; i++) {
        values[i] = parts.value_of(args[i + 1], texts[i]);
    }
    PortScriptsValue answer{};
    const char *problem = parts.ask(name, std::span(values).first(given_count), answer);
    if (problem != nullptr) {
        port_log("[scripts] %s: %s\n", name.c_str(), problem);
        error->error = GDEXTENSION_CALL_ERROR_INVALID_ARGUMENT;
        return;
    }
    const Variant made = parts.variant_of(answer);
    std::memcpy(result, made.bytes.data(), 24); // (it is Nil: nothing to destroy; ours is given away)
}

// ---- Start and stop -----------------------------------------------------------------------------------------------

bool GodotRuntime::Parts::make(const Start &with, std::string &problem) {
    std::vector<std::string> words = {"zeptar", "--headless", "--no-header", "--disable-crash-handler", "--fixed-fps", "60",
                                      "--path", with.project.string(), "--script", with.main_script};
    std::vector<char *> argv;
    std::ranges::transform(words, std::back_inserter(argv), [](std::string &word) { return word.data(); });
    argv.push_back(nullptr);
    no_leak_reports();
    instance = create(static_cast<int>(words.size()), argv.data(), on_init);
    if (instance == nullptr || !find_functions(given.proc)) {
        problem = "Godot did not start";
        return false;
    }
    Variant own = object_variant(instance), engine = object_variant(singleton(name_of("Engine"))), started;
    if (!call_on(own, "start", {}, started) || !call_on(engine, "get_main_loop", {}, loop)
        || type_of(&loop) != GDEXTENSION_VARIANT_TYPE_OBJECT) {
        problem = "the scripts' main loop did not start";
        return false;
    }
    GDExtensionCallableCustomInfo2 info{};
    info.callable_userdata = this;
    info.token = given.token;
    info.call_func = host_call;
    alignas(8) std::array<unsigned char, 16> callable{};
    callable_new(callable.data(), &info);
    Variant host, nothing;
    from_type(GDEXTENSION_VARIANT_TYPE_CALLABLE)(&host, callable.data());
    destructor(GDEXTENSION_VARIANT_TYPE_CALLABLE)(callable.data());
    const bool set = call_on(loop, "set_host", {&host, 1}, nothing);
    destroy_variant(&host);
    problem = set ? "" : "the scripts' main loop has no set_host";
    return set;
}

GodotRuntime::GodotRuntime(std::unique_ptr<Parts> parts) : parts_(std::move(parts)) {}

std::unique_ptr<GodotRuntime> GodotRuntime::start(const Start &with, std::string &problem) {
    auto parts = std::make_unique<Parts>();
    parts->ask = with.ask;
    if (!parts->open(with.library, problem)) {
        return nullptr;
    }
    pthread_attr_t attributes;
    bool made = pthread_attr_init(&attributes) == 0;
    if (made) {
        made = pthread_attr_setstacksize(&attributes, kStackBytes) == 0
               && pthread_create(&parts->thread, &attributes, Parts::run_thread, parts.get()) == 0;
        pthread_attr_destroy(&attributes);
    }
    if (!made) {
        problem = "a thread for Godot could not be made";
        return nullptr;
    }
    std::unique_ptr<GodotRuntime> runtime(new GodotRuntime(std::move(parts))); // (from here its destructor cleans up)
    bool ok = false;
    runtime->parts_->on_thread([&] { ok = runtime->parts_->make(with, problem); }, Parts::Limit::none);
    return ok ? std::move(runtime) : nullptr;
}

GodotRuntime::~GodotRuntime() {
    Parts &parts = *parts_;
    parts.on_thread([&parts] {
        if (parts.instance == nullptr) {
            return;
        }
        if (parts.destroy_variant != nullptr) {
            for (auto &[text, name] : parts.names) {
                parts.destructor(GDEXTENSION_VARIANT_TYPE_STRING_NAME)(&name);
            }
            parts.destroy_variant(&parts.loop);
        }
        parts.destroy(parts.instance);
    }, Parts::Limit::none);
    {
        const std::scoped_lock held(parts.lock);
        parts.quit = true;
        parts.changed.notify_all();
    }
    pthread_join(parts.thread, nullptr); // (the library stays: Godot cannot be unloaded)
}

GodotRuntime::Result GodotRuntime::call(const char *method, std::span<const PortScriptsValue> args) {
    Result out{};
    Parts &parts = *parts_;
    parts.on_thread([&] {
        std::vector<Variant> values;
        std::ranges::transform(args, std::back_inserter(values), [&parts](const PortScriptsValue &arg) { return parts.variant_of(arg); });
        Variant result;
        if (!parts.call_on(parts.loop, method, values, result)) {
            port_log("[scripts] %s could not be called\n", method);
        }
        out.value = parts.value_of(&result, out.text);
        parts.destroy_variant(&result);
        for (Variant &value : values) {
            parts.destroy_variant(&value);
        }
    }, Parts::Limit::longest);
    if (out.value.type == PORT_SCRIPTS_TEXT) {
        out.value.text = nullptr; // (out may move: its text is out.text)
    }
    return out;
}

void GodotRuntime::iterate() {
    Parts &parts = *parts_;
    parts.on_thread([&parts] {
        Variant own = parts.object_variant(parts.instance), result;
        parts.call_on(own, "iteration", {}, result);
        parts.destroy_variant(&result);
    }, Parts::Limit::longest);
}

bool GodotRuntime::in_call() const { return parts_->in_call; }

void GodotRuntime::more_time() {
    parts_->stop_scripts(0);
    parts_->since = std::chrono::steady_clock::now();
}

} // namespace port::scripts

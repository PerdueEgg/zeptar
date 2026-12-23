// A folder no other running game uses: two started at once would otherwise make the scripts' project in the same place, one
// while the other reads it. Main thread.
#ifndef PORT_SCRIPTS_OWN_FOLDER_HPP
#define PORT_SCRIPTS_OWN_FOLDER_HPP

#include <filesystem>
#include <memory>
#include <optional>

namespace port::scripts {

class OwnFolder {
public:
    // The first of `parent`/run, run_2 ... run_8 that nobody has; nullopt: they are all taken, or `parent` cannot be
    // written to. It is held, by a locked file beside it, until this is gone or the program ends, however it does.
    static std::optional<OwnFolder> take(const std::filesystem::path &parent);

    const std::filesystem::path &path() const { return path_; }

private:
    struct Unlock {
        void operator()(void *lock) const;
    };
    using Lock = std::unique_ptr<void, Unlock>;
    static Lock lock(const std::filesystem::path &file);

    OwnFolder(std::filesystem::path path, Lock lock) : path_(std::move(path)), lock_(std::move(lock)) {}

    std::filesystem::path path_;
    Lock lock_;
};

} // namespace port::scripts

#endif

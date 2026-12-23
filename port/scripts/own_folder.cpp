// A folder no other running game uses (own_folder.hpp)
#include "own_folder.hpp"

#include <string>
#include <system_error>
#include <utility>

#ifdef _WIN32
#include <windows.h>
#else
#include <cstdio>
#include <sys/file.h>
#endif

namespace port::scripts {

#ifdef _WIN32
void OwnFolder::Unlock::operator()(void *lock) const { CloseHandle(lock); }

OwnFolder::Lock OwnFolder::lock(const std::filesystem::path &file) {
    constexpr DWORD kSharedWithNobody = 0;
    HANDLE opened = CreateFileW(file.c_str(), GENERIC_WRITE, kSharedWithNobody, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    return Lock(opened != INVALID_HANDLE_VALUE ? opened : nullptr);
}
#else
void OwnFolder::Unlock::operator()(void *lock) const { std::fclose(static_cast<std::FILE *>(lock)); }

OwnFolder::Lock OwnFolder::lock(const std::filesystem::path &file) {
    Lock opened(std::fopen(file.c_str(), "we")); // (e: a program the game starts does not hold it too)
    if (opened && flock(fileno(static_cast<std::FILE *>(opened.get())), LOCK_EX | LOCK_NB) != 0) {
        opened.reset();
    }
    return opened;
}
#endif

std::optional<OwnFolder> OwnFolder::take(const std::filesystem::path &parent) {
    constexpr int kMost = 8;
    std::error_code error;
    std::filesystem::create_directories(parent, error);
    for (int i = 1; i <= kMost; i++) {
        const std::string name = i == 1 ? "run" : "run_" + std::to_string(i);
        if (Lock held = lock(parent / (name + ".lock"))) {
            return OwnFolder(parent / name, std::move(held));
        }
    }
    return std::nullopt;
}

} // namespace port::scripts

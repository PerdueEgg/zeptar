#include "hooks.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>

#include <port/host.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/mman.h>
#include <unistd.h>
#endif

namespace port::plugins {

namespace {

constexpr std::size_t kPadBytes = 16;

// After the instruction (endbr64) some systems' compilers begin every function with
std::uint8_t *pad_of(void *function) {
    constexpr std::array<std::uint8_t, 4> kBranchTarget = {0xF3, 0x0F, 0x1E, 0xFA};
    auto *at = static_cast<std::uint8_t *>(function);
    return std::memcmp(at, kBranchTarget.data(), kBranchTarget.size()) == 0 ? at + kBranchTarget.size() : at;
}

bool write_code(std::uint8_t *at, std::span<const std::uint8_t> bytes) {
#ifdef _WIN32
    DWORD before = 0;
    if (VirtualProtect(at, bytes.size(), PAGE_EXECUTE_READWRITE, &before) == 0) {
        return false;
    }
    std::memcpy(at, bytes.data(), bytes.size());
    DWORD between = 0;
    return VirtualProtect(at, bytes.size(), before, &between) != 0 && FlushInstructionCache(GetCurrentProcess(), at, bytes.size()) != 0;
#else
    const long page = sysconf(_SC_PAGESIZE);
    if (page <= 0) {
        return false;
    }
    const std::size_t into = reinterpret_cast<std::uintptr_t>(at) % static_cast<std::size_t>(page);
    std::uint8_t *first = at - into;
    if (mprotect(first, into + bytes.size(), PROT_READ | PROT_WRITE | PROT_EXEC) != 0) {
        return false;
    }
    std::memcpy(at, bytes.data(), bytes.size());
    return mprotect(first, into + bytes.size(), PROT_READ | PROT_EXEC) == 0;
#endif
}

bool jump_to(std::uint8_t *pad, void *target) {
    std::array<std::uint8_t, 14> code = {0xFF, 0x25, 0, 0, 0, 0}; // jmp [rip + 0], and the address after it
    std::memcpy(code.data() + 6, static_cast<const void *>(&target), sizeof target);
    return write_code(pad, code);
}

} // namespace

const GameName *find_name(std::span<const GameName> names, std::string_view name) {
    const auto at = std::ranges::lower_bound(names, name, {}, [](const GameName &one) { return std::string_view(one.name); });
    return at != names.end() && at->name == name ? &*at : nullptr;
}

std::string Hooks::hook(const std::string &mod, const std::string &function, void *replacement, void **original) {
#if defined(__x86_64__)
    if (replacement == nullptr || original == nullptr) {
        return "it needs a replacement, and a place for the original";
    }
    const GameName *found = find_name(names_, function);
    if (found == nullptr || found->is_function == 0) {
        return "the game has no such function";
    }
    std::uint8_t *pad = pad_of(found->at);
    constexpr const char *kNotWritten = "its code could not be written";
    const auto before = std::ranges::find(hooked_, found, &Hooked::function);
    if (before != hooked_.end()) {
        if (std::ranges::find(before->mods, mod) != before->mods.end()) {
            return "this mod has hooked it already"; // (its original would be itself)
        }
        if (!jump_to(pad, replacement)) {
            return kNotWritten;
        }
        port_log("[mods] %s: hooked %s after %s, which runs only if it calls the original\n", mod.c_str(), function.c_str(),
                 before->mods.back().c_str());
        *original = before->replacement;
        before->replacement = replacement;
        before->mods.push_back(mod);
        return "";
    }
    if (std::memcmp(pad, pad_of(probe_), kPadBytes) != 0) {
        return "it cannot be hooked in this build";
    }
    if (!jump_to(pad, replacement)) {
        return kNotWritten;
    }
    *original = pad + kPadBytes;
    hooked_.push_back({found, replacement, {mod}});
    return "";
#else
    (void)mod, (void)function, (void)replacement, (void)original, (void)names_, (void)probe_, (void)hooked_;
    return "hooks need an x86-64 build";
#endif
}

} // namespace port::plugins

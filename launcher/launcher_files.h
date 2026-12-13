// The launcher's pages, style sheet and Cabin, carried inside the launcher: launcher_files.cpp is written from
// launcher/res/ and third_party/cabin/ by launcher/CMakeLists.txt (launcher_carried_files)
#pragma once

#include <cstddef>
#include <cstring>

struct LauncherFile {
    const char *name; // "setup.rml"
    const unsigned char *data;
    std::size_t size; // (data has a 0 after its size bytes)
};

extern const LauncherFile launcher_files[];
extern const int launcher_file_count;

// The file of that name ("home.rml", "/launcher.rcss"), or nullptr
inline const LauncherFile *launcher_file(const char *name) {
    while (*name == '/' || *name == '.')
        name++;
    for (int i = 0; i < launcher_file_count; i++) {
        if (std::strcmp(launcher_files[i].name, name) == 0)
            return &launcher_files[i];
    }
    return nullptr;
}

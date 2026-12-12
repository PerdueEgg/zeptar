// The game's log function, for the game code the launcher shares (port/platform/disc.c, port/ui/game_art.cpp): its
// lines on the launcher's stderr, as the game prints them
#include <cstdarg>
#include <cstdio>

extern "C" void port_log(const char *format, ...) {
    va_list args;
    va_start(args, format);
    std::vfprintf(stderr, format, args);
    va_end(args);
}

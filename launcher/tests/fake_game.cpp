// A pretend zeptar for the launcher's tests (launcher_test.cpp): it answers the launcher's commands as the game does
// (port/platform/main.c), from what FAKE_GAME_* in its environment say, and otherwise prints a few lines and exits
// with the code --exit gives.
//
//   --data-status            @user-folder FAKE_GAME_FOLDER, @disc FAKE_GAME_DISC (if set), @disc-ok or
//                            @disc-error FAKE_GAME_DISC_ERROR, @done
//   --check-disc PATH        @progress, then @disc PATH and @done, or @error "not it" and exit 1 when PATH has "wrong"
//   --exit N [--lines K]     K lines of output ("line 1" ...), then exit N
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

// one report line, escaped as the game writes them (a backslash doubled, a line break as \n)
static void report(const char *key, const char *value) {
    std::string line = std::string("@") + key + " ";
    for (const char *c = value; *c; c++) {
        if (*c == '\\')
            line += "\\\\";
        else if (*c == '\n')
            line += "\\n";
        else
            line += *c;
    }
    std::printf("%s\n", line.c_str());
}

int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
        if (std::strcmp(argv[i], "--data-status") == 0) {
            const char *folder = std::getenv("FAKE_GAME_FOLDER");
            const char *disc = std::getenv("FAKE_GAME_DISC");
            const char *error = std::getenv("FAKE_GAME_DISC_ERROR");
            std::printf("[disc] some of the game's own output\n");
            report("user-folder", folder ? folder : "");
            if (disc && *disc) {
                report("disc", disc);
                if (error && *error)
                    report("disc-error", error);
                else
                    std::printf("@disc-ok \n");
            }
            std::printf("@done \n");
            return 0;
        }
        if (std::strcmp(argv[i], "--check-disc") == 0 && i + 1 < argc) {
            std::printf("@progress 0.5 Checking the disc\n");
            if (std::strstr(argv[i + 1], "wrong")) {
                std::printf("@error not it\\nreally\n");
                return 1;
            }
            report("disc", argv[i + 1]);
            report("done", "");
            return 0;
        }
        if (std::strcmp(argv[i], "--exit") == 0 && i + 1 < argc) {
            const int code = std::atoi(argv[i + 1]);
            int lines = 3;
            for (int j = 1; j < argc; j++)
                if (std::strcmp(argv[j], "--lines") == 0 && j + 1 < argc)
                    lines = std::atoi(argv[j + 1]);
            for (int n = 1; n <= lines; n++)
                std::fprintf(n % 2 ? stdout : stderr, "line %d\n", n);
            std::fflush(stdout);
            std::fflush(stderr);
            return code;
        }
    }
    std::printf("usage\n");
    return 1;
}

// port/plugins/hooks.hpp on functions compiled as the game's are: calls go to the replacement, the original is there still,
// hooks of several mods chain, and what is not one of the game's functions is refused.
#include "../hooks.hpp"

#include <array>
#include <cstdio>
#include <utility>

extern "C" {
int triple(int a);
int half(int a);
void probe(void);
void port_log(const char *, ...) {}
}

namespace {

using namespace port::plugins;

int failures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                           \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

using Function = int (*)(int);
Function original_1, original_2;
int variable;

int plus_one(int a) { return original_1(a) + 1; }
int times_ten(int a) { return original_2(a) * 10; }
int not_the_games(int a) { return a; }

template <class F>
void *address(F *function) { return reinterpret_cast<void *>(function); }

// (through a pointer the compiler does not know: it would else work the answer out itself)
int call(Function function, int a) {
    Function volatile now = function;
    return now(a);
}

} // namespace

int main() {
    const std::array<GameName, 4> names = {{{"half", address(half), 1}, {"other", address(not_the_games), 1},
                                            {"triple", address(triple), 1}, {"variable", &variable, 0}}};
    CHECK(find_name(names, "triple") == &names[2] && find_name(names, "tripl") == nullptr && find_name(names, "z") == nullptr);
    Hooks hooks(names, address(probe));
    void *original = nullptr;
    CHECK(hooks.hook("a", "triple", address(plus_one), &original).empty());
    original_1 = reinterpret_cast<Function>(original);
    CHECK(call(triple, 5) == 16 && call(half, 9) == 4);
    CHECK(!hooks.hook("a", "triple", address(times_ten), &original).empty() && call(triple, 5) == 16);
    CHECK(hooks.hook("b", "triple", address(times_ten), &original).empty());
    original_2 = reinterpret_cast<Function>(original);
    CHECK(call(triple, 5) == 160);
    for (const char *wrong : {"other", "variable", "none"}) {
        CHECK(!hooks.hook("a", wrong, address(plus_one), &original).empty());
    }
    CHECK(!hooks.hook("a", "half", nullptr, &original).empty() && !hooks.hook("a", "half", address(plus_one), nullptr).empty());
    CHECK(call(not_the_games, 7) == 7 && call(half, 9) == 4);
    std::printf(failures == 0 ? "ok\n" : "%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}

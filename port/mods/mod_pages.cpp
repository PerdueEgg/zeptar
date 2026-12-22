#include <port/mod_pages.h>

#include <algorithm>
#include <cstddef>
#include <deque>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

struct Page {
    int number;
    std::string title, words;
    std::vector<std::string> choices;
};

struct Answer {
    int page, choice;
};

struct Pages {
    std::deque<Page> waiting;
    std::deque<Answer> answers;
    int last = 0; // the last number given
};

Pages &pages() {
    static Pages state;
    return state;
}

std::vector<std::string> lines_of(std::string_view text) {
    std::vector<std::string> out;
    while (!text.empty()) {
        const std::size_t end = std::min(text.find('\n'), text.size());
        if (end > 0) {
            out.emplace_back(text.substr(0, end));
        }
        text.remove_prefix(std::min(end + 1, text.size()));
    }
    return out;
}

} // namespace

extern "C" int port_mod_pages_add(const char *title, const char *words, const char *choices) {
    Pages &state = pages();
    std::vector<std::string> lines = lines_of(choices);
    if (state.waiting.size() >= PORT_MOD_PAGES_WAITING || lines.size() > PORT_MOD_PAGE_CHOICES) {
        return 0;
    }
    state.waiting.push_back({++state.last, title, words, std::move(lines)});
    return state.last;
}

extern "C" int port_mod_pages_take_answer(int *page, int *choice) {
    Pages &state = pages();
    if (state.answers.empty()) {
        return 0;
    }
    *page = state.answers.front().page;
    *choice = state.answers.front().choice;
    state.answers.pop_front();
    return 1;
}

extern "C" void port_mod_pages_clear(void) { // (the numbers go on, so that an old page's is no new one's)
    pages().waiting.clear();
    pages().answers.clear();
}

extern "C" int port_mod_pages_first(void) { return pages().waiting.empty() ? 0 : pages().waiting.front().number; }

extern "C" const char *port_mod_pages_title(void) { return pages().waiting.empty() ? "" : pages().waiting.front().title.c_str(); }

extern "C" const char *port_mod_pages_words(void) { return pages().waiting.empty() ? "" : pages().waiting.front().words.c_str(); }

extern "C" int port_mod_pages_choice_count(void) {
    return pages().waiting.empty() ? 0 : static_cast<int>(pages().waiting.front().choices.size());
}

extern "C" const char *port_mod_pages_choice(int choice) {
    const bool there = choice >= 0 && choice < port_mod_pages_choice_count();
    return there ? pages().waiting.front().choices[static_cast<std::size_t>(choice)].c_str() : "";
}

extern "C" void port_mod_pages_answer(int page, int choice) {
    Pages &state = pages();
    if (page == 0 || page != port_mod_pages_first()) {
        return;
    }
    const bool there = choice >= 0 && choice < port_mod_pages_choice_count();
    state.answers.push_back({page, there ? choice : PORT_MOD_PAGE_CLOSED});
    state.waiting.pop_front();
}

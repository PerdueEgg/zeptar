// Text put into the launcher's pages (window.h) as RML
#pragma once

#include <string>
#include <string_view>

namespace launcher {

// "a < b" as "a &lt; b": text made safe to put in RML (&, <, > and "); a newline becomes a line break
inline std::string rml_escaped(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (char c : text) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        case '\n': out += "<br/>"; break;
        default: out += c;
        }
    }
    return out;
}

} // namespace launcher

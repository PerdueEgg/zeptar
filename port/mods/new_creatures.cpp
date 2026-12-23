#include "new_creatures.hpp"

#include <algorithm>
#include <utility>

#include "keys.hpp"

namespace port::mods {

std::string NewCreatures::add(const std::string &mod, const port::area::NewKind &kind, const std::filesystem::path &mod_folder) {
    if (!is_key(kind.key)) {
        return kKeyRule;
    }
    if (find(mod, kind.key) != nullptr) {
        return "there is one of that name";
    }
    NewCreature made{full_key(mod, kind.key), kind.name, kind.record, {mod_folder / "creatures" / kind.key}};
    if (const NewCreature *base = find(mod, kind.copy_of)) {
        made.record = port::area::merged(base->record, kind.record);
        made.name = kind.name.empty() ? base->name : kind.name;
        made.folders.insert(made.folders.end(), base->folders.begin(), base->folders.end());
    } else if (!kind.from_area) {
        return "\"copy_of\" is a kind's number in the area \"from_area\", or a new kind named before it";
    }
    all_.push_back(std::move(made));
    return "";
}

const NewCreature *NewCreatures::find(std::string_view mod, std::string_view name) const {
    const auto found = std::ranges::find(all_, full_key(mod, name), &NewCreature::key);
    return found != all_.end() ? &*found : nullptr;
}

} // namespace port::mods

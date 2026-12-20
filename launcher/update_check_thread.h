#pragma once
// The launcher's check for the latest release while the game runs (docs/LAUNCHER.md, "Updates"), on a thread of its own:
// once as the game starts (the network at most once an hour), then whenever the game asks (the F1 menu's Check for
// Updates: update-check.json, answered in update-checked.json, update_request.h). What it finds is kept in update.json,
// which the game reads. Without a window, so it is tested on its own (tests/launcher_test.cpp).
#include <atomic>
#include <filesystem>
#include <optional>
#include <string>
#include <thread>

#include "update_check.h"

namespace launcher {

class UpdateCheckThread {
public:
    // Nothing starts for a developer's build (`version` "") or with ZEPTAR_UPDATE_CHECK=0
    UpdateCheckThread(std::filesystem::path state_file, std::string version);
    // stopped: its download ended, a request not yet taken left unanswered
    ~UpdateCheckThread();
    UpdateCheckThread(const UpdateCheckThread &) = delete;
    UpdateCheckThread &operator=(const UpdateCheckThread &) = delete;

private:
    void run();
    bool check(UpdatePace pace); // whether the network told the latest release
    std::optional<std::string> fetch();

    std::filesystem::path state_file_;
    std::string version_;
    std::atomic<bool> stopping_{false};
    std::thread thread_;
};

} // namespace launcher

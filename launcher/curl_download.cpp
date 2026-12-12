// A file fetched with curl (curl_download.h)
#include "curl_download.h"

#include "process.h"

#include <chrono>
#include <cstdlib>
#include <thread>

#include <system_error>
#include <vector>

#ifndef ZEPTAR_VERSION
#define ZEPTAR_VERSION ""
#endif

namespace launcher {
namespace {

namespace fs = std::filesystem;

constexpr int poll_ms = 100;

std::string curl_program() {
#ifdef _WIN32
    // Windows' own, not whatever else is on PATH
    const char *root = std::getenv("SystemRoot");
    return std::string(root ? root : "C:\\Windows") + "\\System32\\curl.exe";
#else
    return "curl";
#endif
}

std::uint64_t size_so_far(const fs::path &file) {
    std::error_code error;
    const std::uintmax_t size = fs::file_size(file, error);
    return error ? 0 : static_cast<std::uint64_t>(size);
}

// What curl's exit code means, for the player.
std::string curl_failure(int code) {
    switch (code) {
    case 6:
    case 7:
    case 28:
        return "the server could not be reached (no network?)";
    case 22:
        return "the server does not have the file";
    case 63:
        return "the file is larger than any release's";
    default:
        return "curl stopped with code " + std::to_string(code);
    }
}

} // namespace

std::string curl_download(const DownloadRequest &request, const DownloadProgress &progress) {
    std::error_code error;
    fs::remove(request.to, error);
    const std::string program = curl_program();
    const std::string to = utf8(request.to);
    const std::string most = std::to_string(request.most_bytes);
    const char *protocols = request.protocols == Protocols::https_only ? "=https" : "=https,file";
    const std::string agent = std::string("zeptar-launcher/") + (ZEPTAR_VERSION[0] ? ZEPTAR_VERSION : "dev");
    ProcessSpec spec;
    spec.argv = {program, "-fsSL", "--proto", protocols, "--proto-redir", "=https", "--connect-timeout", "20",
                 "--retry", "2", "--max-filesize", most, "-A", agent, "-o", to, request.url};
    std::string started_why;
    std::unique_ptr<Process> process = Process::start(spec, started_why);
    if (!process)
        return "cannot start curl (is it installed?): " + started_why;
    bool stopped = false;
    std::optional<int> ended;
    while (!(ended = process->exit_code())) {
        (void)process->read(false); // (its few error lines: the pipe kept from filling)
        if (!stopped && progress && !progress(size_so_far(request.to))) {
            stopped = true;
            process->kill();
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(poll_ms));
    }
    const int code = *ended;
    std::string why;
    if (stopped)
        why = "stopped";
    else if (code != 0)
        why = curl_failure(code);
    else if (size_so_far(request.to) > request.most_bytes)
        why = "the file is larger than any release's";
    if (!why.empty())
        fs::remove(request.to, error);
    else if (progress)
        (void)progress(size_so_far(request.to));
    return why;
}

} // namespace launcher

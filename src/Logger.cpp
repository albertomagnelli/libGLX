//
// ge2 - Logging-Implementierung: Sink-Verwaltung, Konsolen- und Datei-Sink.
//
#include "GLX/Logger.hpp"

#include <cstdio>
#include <ctime>
#include <fstream>
#include <iostream>
#include <memory>
#include <mutex>
#include <sstream>

namespace glx::log {
namespace {

std::mutex g_sinkMutex;
std::vector<Sink> g_sinks;
bool g_sinksInitialized = false;

std::string_view shortFile(std::string_view path) noexcept {
    const auto pos = path.find_last_of("/\\");
    return pos == std::string_view::npos ? path : path.substr(pos + 1);
}

std::string formatTime(const std::chrono::system_clock::time_point& tp, bool wallClock) {
    using namespace std::chrono;
    const auto secs = floor<seconds>(tp);
    const auto ms = duration_cast<milliseconds>(tp - secs).count();
    const std::time_t t = system_clock::to_time_t(secs);
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buffer[32];
    if (wallClock) {
        std::snprintf(buffer, sizeof(buffer), "%02d.%02d.%02d %02d:%02d:%02d.%03d",
                      tm.tm_mday, tm.tm_mon + 1, tm.tm_year % 100,
                      tm.tm_hour, tm.tm_min, tm.tm_sec, static_cast<int>(ms));
    } else {
        std::snprintf(buffer, sizeof(buffer), "%02d:%02d:%02d.%03d",
                      tm.tm_hour, tm.tm_min, tm.tm_sec, static_cast<int>(ms));
    }
    return buffer;
}

const char* colorCode(Level lvl) noexcept {
    switch (lvl) {
        case Level::Trace: return "90";
        case Level::Debug: return "36";
        case Level::Info: return "32";
        case Level::Warn: return "33";
        case Level::Error: return "31";
        case Level::Critical: return "1;31";
        case Level::Off: return "0";
    }
    return "0";
}

} // namespace

std::string_view toString(Level lvl) noexcept {
    switch (lvl) {
        case Level::Trace: return "TRACE";
        case Level::Debug: return "DEBUG";
        case Level::Info: return "INFO ";
        case Level::Warn: return "WARN ";
        case Level::Error: return "ERROR";
        case Level::Critical: return "CRIT ";
        case Level::Off: return "OFF  ";
    }
    return "?????";
}

void dispatch(const Record& record) {
    std::scoped_lock lock(g_sinkMutex);
    if (!g_sinksInitialized) {
        g_sinks.push_back(consoleSink());
        g_sinksInitialized = true;
    }
    for (const auto& sink : g_sinks) {
        if (sink) {
            sink(record);
        }
    }
}

void addSink(Sink sink) {
    std::scoped_lock lock(g_sinkMutex);
    if (!g_sinksInitialized) {
        g_sinks.push_back(consoleSink());
        g_sinksInitialized = true;
    }
    g_sinks.push_back(std::move(sink));
}

void setSinks(std::vector<Sink> sinks) {
    std::scoped_lock lock(g_sinkMutex);
    g_sinks = std::move(sinks);
    g_sinksInitialized = true;
}

void resetSinks() {
    std::scoped_lock lock(g_sinkMutex);
    g_sinks.clear();
    g_sinksInitialized = true;
}

Sink consoleSink() {
    return [](const Record& r) {
        using namespace std::chrono;
        const auto secs = floor<seconds>(r.time);
        const auto ms = duration_cast<milliseconds>(r.time - secs).count();
        const std::time_t t = system_clock::to_time_t(secs);
        std::tm tm{};
#if defined(_WIN32)
        localtime_s(&tm, &t);
#else
        localtime_r(&t, &tm);
#endif
        char ts[16];
        std::snprintf(ts, sizeof(ts), "%02d:%02d:%02d.%03d", tm.tm_hour, tm.tm_min, tm.tm_sec,
                      static_cast<int>(ms));
        const bool withLocation = r.level <= Level::Debug || r.level >= Level::Error;
        const std::string line = withLocation
            ? std::format("\x1b[{}m{} {:<5} [{}] {}\x1b[0m \x1b[90m({}:{})\x1b[0m\n",
                          colorCode(r.level), ts, toString(r.level), r.category, r.message,
                          shortFile(r.location.file_name()), r.location.line())
            : std::format("\x1b[{}m{} {:<5} [{}] {}\x1b[0m\n", colorCode(r.level), ts,
                          toString(r.level), r.category, r.message);
        FILE* const out = r.level >= Level::Error ? stderr : stdout;
        std::fwrite(line.data(), 1, line.size(), out);
        std::fflush(out);
    };
}

Sink fileSink(const std::string& path) {
    struct State {
        std::ofstream stream;
        std::mutex mutex;
    };
    auto state = std::make_shared<State>();
    state->stream.open(path, std::ios::out | std::ios::app);
    if (!state->stream) {
        std::fprintf(stderr, "ge2: Logdatei '%s' konnte nicht geoeffnet werden\n", path.c_str());
    }
    return [state](const Record& r) {
        std::scoped_lock lock(state->mutex);
        if (!state->stream) {
            return;
        }
        state->stream << formatTime(r.time, true) << ' ' << toString(r.level) << " ["
                      << r.category << "] " << r.message << " ("
                      << shortFile(r.location.file_name()) << ':' << r.location.line() << ")\n";
        state->stream.flush();
    };
}

} // namespace glx::log

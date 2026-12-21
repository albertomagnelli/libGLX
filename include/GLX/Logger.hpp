//
// ge2 - Modernes Logging (std::format, Sinks, Level, Quellort, Thread-sicher).
//
#pragma once

#include "Types.hpp"

#include <atomic>
#include <chrono>
#include <format>
#include <functional>
#include <source_location>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace glx::log {

enum class Level : u8 {
    Trace = 0,
    Debug = 1,
    Info = 2,
    Warn = 3,
    Error = 4,
    Critical = 5,
    Off = 6,
};

struct Record {
    Level level;
    std::string_view category;
    std::string message;
    std::source_location location;
    std::chrono::system_clock::time_point time;
    std::thread::id thread;
};

using Sink = std::function<void(const Record&)>;

inline std::atomic<Level> g_level{Level::Info};

[[nodiscard]] inline bool enabled(Level lvl) noexcept {
    return lvl != Level::Off && lvl >= g_level.load(std::memory_order_relaxed);
}

inline void setLevel(Level lvl) noexcept {
    g_level.store(lvl, std::memory_order_relaxed);
}

[[nodiscard]] inline Level level() noexcept {
    return g_level.load(std::memory_order_relaxed);
}

/// Zentrale Ausgabe an alle registrierten Sinks (mutex-geschuetzt, in Log.cpp).
void dispatch(const Record& record);

/// Haengt einen Sink an. Ohne eigene Sinks ist der Konsolen-Sink aktiv.
void addSink(Sink sink);
void setSinks(std::vector<Sink> sinks);
void resetSinks();

/// Farbige Konsolenausgabe (ANSI), Zeitstempel, Level, Kategorie, Ort.
[[nodiscard]] Sink consoleSink();
/// Haengt Zeilen an eine Datei an (wird erst beim ersten Log angelegt).
[[nodiscard]] Sink fileSink(const std::string& path);

[[nodiscard]] std::string_view toString(Level lvl) noexcept;

template <typename... Args>
void write(Level lvl, std::string_view category, std::source_location loc,
           std::format_string<Args...> fmt, Args&&... args) {
    if (!enabled(lvl)) {
        return;
    }
    dispatch(Record{
        .level = lvl,
        .category = category,
        .message = std::format(fmt, std::forward<Args>(args)...),
        .location = loc,
        .time = std::chrono::system_clock::now(),
        .thread = std::this_thread::get_id(),
    });
}

} // namespace glx::log

#define LOG_IMPL(lvl, cat, ...)                                                                 \
    do {                                                                                            \
        if (::glx::log::enabled(::glx::log::Level::lvl)) {                                          \
            ::glx::log::write(::glx::log::Level::lvl, (cat), std::source_location::current(),       \
                              __VA_ARGS__);                                                         \
        }                                                                                           \
    } while (false)

#define LOG_TRACE(cat, ...) LOG_IMPL(Trace, cat, __VA_ARGS__)
#define LOG_DEBUG(cat, ...) LOG_IMPL(Debug, cat, __VA_ARGS__)
#define LOG_INFO(cat, ...) LOG_IMPL(Info, cat, __VA_ARGS__)
#define LOG_WARN(cat, ...) LOG_IMPL(Warn, cat, __VA_ARGS__)
#define LOG_ERROR(cat, ...) LOG_IMPL(Error, cat, __VA_ARGS__)
#define LOG_CRITICAL(cat, ...) LOG_IMPL(Critical, cat, __VA_ARGS__)

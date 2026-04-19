#include "logger.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <ctime>
#include <iomanip>
#include <iostream>

namespace {
Logger::Level g_level = Logger::Level::INFO;
}

void Logger::setLevel(const std::string& name) {
    std::string s = name;
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    if (s == "DEBUG") g_level = Level::DEBUG;
    else if (s == "INFO") g_level = Level::INFO;
    else if (s == "WARN") g_level = Level::WARN;
    else if (s == "ERROR") g_level = Level::ERROR;
}

Logger::Level Logger::level() {
    return g_level;
}

const char* Logger::levelName(Level level) {
    switch (level) {
        case Level::DEBUG: return "DEBUG";
        case Level::INFO: return "INFO";
        case Level::WARN: return "WARN";
        case Level::ERROR: return "ERROR";
    }
    return "INFO";
}

void Logger::log(Level level, const std::string& msg) {
    if (static_cast<int>(level) < static_cast<int>(g_level)) {
        return;
    }

    using clock = std::chrono::system_clock;
    const auto now = clock::now();
    const auto t = clock::to_time_t(now);
    std::tm tm_buf{};
    localtime_r(&t, &tm_buf);

    std::ostream& os = (level == Level::ERROR) ? std::cerr : std::cout;
    os << "[" << levelName(level) << "] " << std::put_time(&tm_buf, "%Y-%m-%d %H:%M:%S") << " " << msg << std::endl;
}

void Logger::debug(const std::string& msg) { log(Level::DEBUG, msg); }
void Logger::info(const std::string& msg) { log(Level::INFO, msg); }
void Logger::warn(const std::string& msg) { log(Level::WARN, msg); }
void Logger::error(const std::string& msg) { log(Level::ERROR, msg); }

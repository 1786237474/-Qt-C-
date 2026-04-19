#pragma once

#include <string>

class Logger {
public:
    enum class Level {
        DEBUG = 0,
        INFO = 1,
        WARN = 2,
        ERROR = 3
    };

    static void setLevel(const std::string& name);
    static Level level();

    static void debug(const std::string& msg);
    static void info(const std::string& msg);
    static void warn(const std::string& msg);
    static void error(const std::string& msg);

private:
    static void log(Level level, const std::string& msg);
    static const char* levelName(Level level);
};

#ifndef LOGGER_H
#define LOGGER_H

#include <iostream>
#include <fstream>
#include <string>
#include <chrono>
#include <iomanip>
#include <sstream>

enum class LogLevel {
    INFO,
    WARN,
    ERROR,
    DEBUG_LOG
};
inline bool ENABLE_LOGGING = true;

inline std::string currentTime() {
    auto now = std::chrono::system_clock::now();
    auto t = std::chrono::system_clock::to_time_t(now);

    std::tm tm{};
    localtime_r(&t, &tm);

    std::ostringstream oss;
    oss << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

inline void log(LogLevel level, const std::string& msg) {
if(!ENABLE_LOGGING) return ;

    static std::ofstream file("app.log", std::ios::app);

    std::string levelStr;
    switch (level) {
        case LogLevel::INFO: levelStr = "INFO"; break;
        case LogLevel::WARN: levelStr = "WARN"; break;
        case LogLevel::ERROR: levelStr = "ERROR"; break;
        case LogLevel::DEBUG_LOG: levelStr = "DEBUG"; break;
    }

    std::string output = "[" + levelStr + "] " + currentTime() + " : " + msg;

    // ✅ Always write to file
    file << output << std::endl;

    // ❌ Only show minimal logs on console
    if (level == LogLevel::ERROR) {
        std::cout << output << std::endl;
    }
}

#define LOG_INFO(msg)  log(LogLevel::INFO, msg)
#define LOG_WARN(msg)  log(LogLevel::WARN, msg)
#define LOG_ERROR(msg) log(LogLevel::ERROR, msg)

#ifdef DEBUG
#define LOG_DEBUG(msg) log(LogLevel::DEBUG_LOG, msg)
#else
#define LOG_DEBUG(msg)
#endif

#endif

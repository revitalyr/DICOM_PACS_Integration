#pragma once

#include <string>
#include <fstream>
#include <mutex>
#include <memory>
#include <iostream>

namespace dicom_gateway {

enum class LogLevel {
    DEBUG = 0,
    INFO = 1,
    WARNING = 2,
    ERROR = 3
};

class Logger {
public:
    static Logger& instance();
    
    void set_level(LogLevel level);
    void set_file(const std::string& filename);
    void enable_console(bool enable);
    
    void debug(const std::string& message);
    void info(const std::string& message);
    void warning(const std::string& message);
    void error(const std::string& message);
    
    template<typename... Args>
    void debug_fmt(const std::string& format, Args&&... args);
    
    template<typename... Args>
    void info_fmt(const std::string& format, Args&&... args);
    
    template<typename... Args>
    void warning_fmt(const std::string& format, Args&&... args);
    
    template<typename... Args>
    void error_fmt(const std::string& format, Args&&... args);
    
private:
    Logger() = default;
    ~Logger();
    
    void log(LogLevel level, const std::string& message);
    std::string format_message(LogLevel level, const std::string& message) const;
    std::string level_to_string(LogLevel level) const;
    
    LogLevel current_level_ = LogLevel::INFO;
    std::unique_ptr<std::ofstream> file_stream_;
    bool console_enabled_ = true;
    std::mutex mutex_;
};

// Template implementations
template<typename... Args>
void Logger::debug_fmt(const std::string& format, Args&&... args) {
    if (current_level_ <= LogLevel::DEBUG) {
        size_t size = snprintf(nullptr, 0, format.c_str(), args...) + 1;
        std::unique_ptr<char[]> buf(new char[size]);
        snprintf(buf.get(), size, format.c_str(), args...);
        debug(std::string(buf.get(), buf.get() + size - 1));
    }
}

template<typename... Args>
void Logger::info_fmt(const std::string& format, Args&&... args) {
    if (current_level_ <= LogLevel::INFO) {
        size_t size = snprintf(nullptr, 0, format.c_str(), args...) + 1;
        std::unique_ptr<char[]> buf(new char[size]);
        snprintf(buf.get(), size, format.c_str(), args...);
        info(std::string(buf.get(), buf.get() + size - 1));
    }
}

template<typename... Args>
void Logger::warning_fmt(const std::string& format, Args&&... args) {
    if (current_level_ <= LogLevel::WARNING) {
        size_t size = snprintf(nullptr, 0, format.c_str(), args...) + 1;
        std::unique_ptr<char[]> buf(new char[size]);
        snprintf(buf.get(), size, format.c_str(), args...);
        warning(std::string(buf.get(), buf.get() + size - 1));
    }
}

template<typename... Args>
void Logger::error_fmt(const std::string& format, Args&&... args) {
    if (current_level_ <= LogLevel::ERROR) {
        size_t size = snprintf(nullptr, 0, format.c_str(), args...) + 1;
        std::unique_ptr<char[]> buf(new char[size]);
        snprintf(buf.get(), size, format.c_str(), args...);
        error(std::string(buf.get(), buf.get() + size - 1));
    }
}

// Convenience macros
#define LOG_DEBUG(msg) Logger::instance().debug(msg)
#define LOG_INFO(msg) Logger::instance().info(msg)
#define LOG_WARNING(msg) Logger::instance().warning(msg)
#define LOG_ERROR(msg) Logger::instance().error(msg)

#define LOG_DEBUG_FMT(fmt, ...) Logger::instance().debug_fmt(fmt, __VA_ARGS__)
#define LOG_INFO_FMT(fmt, ...) Logger::instance().info_fmt(fmt, __VA_ARGS__)
#define LOG_WARNING_FMT(fmt, ...) Logger::instance().warning_fmt(fmt, __VA_ARGS__)
#define LOG_ERROR_FMT(fmt, ...) Logger::instance().error_fmt(fmt, __VA_ARGS__)

} // namespace dicom_gateway

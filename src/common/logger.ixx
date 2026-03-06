module;

#include <iostream>
#include <fstream>
#include <string>
#include <mutex>
#include <atomic>
#include <source_location>
#include <format>

export module logger;

import types;

export namespace dicom_logs {

class Logger {
public:
    enum class LogLevel {
        DEBUG = 0,
        INFO = 1,
        WARNING = 2,
        ERROR = 3
    };

    static Logger& instance() noexcept {
        static Logger logger;
        return logger;
    }

    void set_level(LogLevel level) noexcept {
        m_level.store(level);
    }

    void enable_console(bool enabled) noexcept {
        m_console_enabled.store(enabled);
    }

    void enable_file(bool enabled, const dicom_types::String& filename = "dicom_gateway.log") noexcept {
        m_file_enabled.store(enabled);
        if (enabled && !m_file.is_open()) {
            m_file.open(filename, std::ios::app);
        }
    }

    template<typename... Args>
    void log(LogLevel level, const std::format_string<Args...> fmt, Args&&... args) {
        auto loc = std::source_location::current();
        log_impl(level, std::format(fmt, std::forward<Args>(args)...), loc);
    }

    void log(LogLevel level, const dicom_types::String& message) {
        auto loc = std::source_location::current();
        log_impl(level, message, loc);
    }

private:
    Logger() noexcept : m_level(LogLevel::INFO), m_console_enabled(true), m_file_enabled(false) {}
    ~Logger() noexcept {
        if (m_file.is_open()) {
            m_file.close();
        }
    }

    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    void log_impl(LogLevel level, const dicom_types::String& message, const std::source_location& loc = std::source_location::current()) {
        if (level >= m_level.load()) {
            auto formatted_message = std::format("[{}] [{}:{}] {}", 
                level_to_string(level), 
                loc.file_name(), 
                loc.line(), 
                message);
            
            if (m_console_enabled.load()) {
                std::cerr << formatted_message << std::endl;
            }
            
            if (m_file_enabled.load() && m_file.is_open()) {
                m_file << formatted_message << std::endl;
            }
        }
    }

    static const char* level_to_string(LogLevel level) noexcept {
        switch (level) {
            case LogLevel::DEBUG: return "DEBUG";
            case LogLevel::INFO: return "INFO";
            case LogLevel::WARNING: return "WARNING";
            case LogLevel::ERROR: return "ERROR";
            default: return "UNKNOWN";
        }
    }

    std::atomic<LogLevel> m_level;
    std::atomic<bool> m_console_enabled;
    std::atomic<bool> m_file_enabled;
    std::ofstream m_file;
};

} // namespace dicom_gateway

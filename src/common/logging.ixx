module;

#include <string>
#include <format>
#include <source_location>

export module logging;

import logger;
import types;

export namespace dicom_logs {

// Log function implementations
export template<typename... Args>
void LOG_INFO_FMT(std::format_string<Args...> fmt, Args&&... args) {
    dicom_logs::Logger::instance().log(dicom_logs::Logger::LogLevel::INFO, fmt, std::forward<Args>(args)...);
}

export template<typename... Args>
void LOG_WARNING_FMT(std::format_string<Args...> fmt, Args&&... args) {
    dicom_logs::Logger::instance().log(dicom_logs::Logger::LogLevel::WARNING, fmt, std::forward<Args>(args)...);
}

export template<typename... Args>
void LOG_ERROR_FMT(std::format_string<Args...> fmt, Args&&... args) {
    dicom_logs::Logger::instance().log(dicom_logs::Logger::LogLevel::ERROR, fmt, std::forward<Args>(args)...);
}

export template<typename... Args>
void LOG_DEBUG_FMT(std::format_string<Args...> fmt, Args&&... args) {
    dicom_logs::Logger::instance().log(dicom_logs::Logger::LogLevel::DEBUG, fmt, std::forward<Args>(args)...);
}

export inline void LOG_DEBUG(const dicom_types::String& msg) {
    dicom_logs::Logger::instance().log(dicom_logs::Logger::LogLevel::DEBUG, msg);
}

export inline void LOG_INFO(const dicom_types::String& msg) {
    dicom_logs::Logger::instance().log(dicom_logs::Logger::LogLevel::INFO, msg);
}

export inline void LOG_WARNING(const dicom_types::String& msg) {
    dicom_logs::Logger::instance().log(dicom_logs::Logger::LogLevel::WARNING, msg);
}

export inline void LOG_ERROR(const dicom_types::String& msg) {
    dicom_logs::Logger::instance().log(dicom_logs::Logger::LogLevel::ERROR, msg);
}

} // namespace dicom_gateway

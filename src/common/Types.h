#pragma once

#include <string>
#include <vector>
#include <memory>
#include <chrono>
#include <filesystem>
#include <optional>
#include <stdexcept>

namespace dicom_gateway {

// Forward declarations
struct DicomDataset;
struct StudyInfo;
struct PatientInfo;

using ByteArray = std::vector<uint8_t>;
using Timestamp = std::chrono::system_clock::time_point;

// DICOM identifiers
using StudyInstanceUID = std::string;
using SeriesInstanceUID = std::string;
using SOPInstanceUID = std::string;
using PatientID = std::string;

// Result type for error handling
template<typename T>
class Result {
public:
    static Result success(T value) {
        return Result{std::move(value), std::nullopt};
    }
    
    static Result error(std::string error) {
        return Result{T{}, std::move(error)};
    }
    
    bool is_success() const { return !error_.has_value(); }
    bool is_error() const { return error_.has_value(); }
    
    const T& value() const { 
        if (is_error()) throw std::runtime_error("Accessing value of error result");
        return value_; 
    }
    
    T& value() { 
        if (is_error()) throw std::runtime_error("Accessing value of error result");
        return value_; 
    }
    
    const std::string& error() const { 
        if (is_success()) throw std::runtime_error("Accessing error of success result");
        return *error_; 
    }
    
private:
    T value_;
    std::optional<std::string> error_;
    
    Result(T value, std::optional<std::string> error)
        : value_(std::move(value)), error_(std::move(error)) {}
};

// Configuration structures
struct DicomServerConfig {
    std::string host;
    uint16_t port;
    std::string calling_aet;
    std::string called_aet;
    std::chrono::seconds timeout{30};
};

struct OrthancConfig {
    std::string url;
    std::string username;
    std::string password;
};

struct ProcessingConfig {
    std::filesystem::path storage_path;
    std::filesystem::path temp_path;
    bool enable_transcoding = true;
    std::vector<std::string> supported_formats = {"PNG", "JPEG", "MP4"};
};

// Main configuration
struct GatewayConfig {
    DicomServerConfig dicom_server;
    OrthancConfig orthanc;
    ProcessingConfig processing;
    uint32_t max_concurrent_studies = 10;
    std::chrono::seconds cleanup_interval{300};
};

// DICOM operation types
enum class DicomOperation {
    C_STORE,
    C_FIND,
    C_MOVE,
    C_ECHO
};

// Processing status
enum class ProcessingStatus {
    PENDING,
    IN_PROGRESS,
    COMPLETED,
    FAILED
};

// Study routing decision
enum class RoutingDecision {
    STORE_LOCAL,
    FORWARD_TO_PACS,
    REJECT,
    TRANSCODE
};

} // namespace dicom_gateway

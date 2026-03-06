module;

// Standard library includes
#include <string>
#include <string_view>
#include <thread>
#include <future>
#include <csignal>
#include <vector>
#include <chrono>
#include <memory>
#include <optional>
#include <functional>
#include <source_location>
#include <fstream>
#include <iostream>
#include <mutex>
#include <atomic>
#include <format>
#include <filesystem>
#include <expected>
#include <exception>
#include <print>
#include <cstdint>
#include <variant>
#include <ranges>
#include <algorithm>
#include <stop_token>
#include <charconv>

// External libraries (DCMTK and FFmpeg don't support modules)
#pragma warning(push)
#pragma warning(disable:4251)   // suppress "needs dll-interface" warning
#include <dcmtk/dcmdata/dcdatset.h>
#pragma warning(pop)

export module common;

import logger;
import logging;
import types;
import error_handling;
import dicom_types;

export namespace dicom_gateway {

// Re-export everything from submodules for convenience
using namespace dicom_types;
using namespace dicom_errors;
using namespace dicom_logs;

// Primitive type aliases
export using Size = std::size_t;  // for container, array sizes
export using Count = std::size_t;  // for item counters
export using OperationCount = std::size_t;  // for operation counters
export using Int8 = int8_t;
export using UInt8 = uint8_t;
export using Int16 = int16_t;
export using UInt16 = uint16_t;
export using Int32 = int32_t;
export using UInt32 = uint32_t;
export using Int64 = int64_t;
export using UInt64 = uint64_t;
export using Float32 = float;
export using Float64 = double;
export using Bool = bool;

// Standard container aliases
export template<typename T>
using Vector = std::vector<T>;
export template<typename T>
using UniquePtr = std::unique_ptr<T>;
export template<typename T>
using SharedPtr = std::shared_ptr<T>;
export template<typename T>
using Optional = std::optional<T>;
export template<typename T>
using StdFunction = std::function<T>;

// String and path aliases
export using String = std::string;
export using StringView = std::string_view;
export using FilePath = std::filesystem::path;
export using JsonString = std::string;
export using XmlString = std::string;

// Time-related aliases
export using Timestamp = std::chrono::system_clock::time_point;
export using Milliseconds = std::chrono::milliseconds;
export using Seconds = std::chrono::seconds;
export using Minutes = std::chrono::minutes;
export using Hours = std::chrono::hours;

// Network and protocol aliases
export using Url = String;
export using HostAddress = String;
export using PortNo = UInt16;
export using Timeout = Seconds;

// Semantic string aliases for healthcare
export using Username = String;
export using Password = String;
export using ErrorMessage = String;
export using SessionId = String;
export using LogMessage = String;
export using Modality = String;
export using PatientName = String;
export using PatientID = String;
export using AccessionNumber = String;
export using InstitutionName = String;
export using ReferringPhysician = String;
export using StudyDescription = String;
export using SeriesDescription = String;
export using StudyInstanceUID = String;
export using SeriesInstanceUID = String;
export using SOPInstanceUID = String;
export using SopClassUid = String;
export using TransferSyntax = String;
export using CharacterSet = String;

// File and I/O aliases
export using File = std::ofstream;
export using InputStream = std::istream;
export using OutputStream = std::ostream;

// Atomic and threading aliases
export template<typename T>
using Atomic = std::atomic<T>;
export using Thread = std::thread;
export using JThread = std::jthread;
export using StopToken = std::stop_token;
export using Mutex = std::mutex;
export using LockGuard = std::lock_guard<Mutex>;

// Exception aliases
export using Exception = std::exception;
export using FilesystemError = std::filesystem::filesystem_error;

// Byte data aliases
export using ByteArray = Vector<UInt8>;
export using Byte = UInt8;

// Factory for make_unique
export template<typename T, typename... Args>
UniquePtr<T> make_unique(Args&&... args) {
    return std::make_unique<T>(std::forward<Args>(args)...);
}

// Forward declarations for pointer aliases (except DcmDataset which is already defined)
export class IDicomClient;
export class IDicomServer;
export class IOrthancConnector;
export class IStudyRouter;
export class IFfmpegTranscoder;
export class IDicomToolkitAdapter;
export struct RoutingRule;

// Semantic pointer aliases
export using DcmDatasetPtr = UniquePtr<DcmDataset>;
export using IDicomClientPtr = UniquePtr<IDicomClient>;
export using IDicomServerPtr = UniquePtr<IDicomServer>;
export using IOrthancConnectorPtr = UniquePtr<IOrthancConnector>;
export using IStudyRouterPtr = UniquePtr<IStudyRouter>;
export using IFfmpegTranscoderPtr = SharedPtr<IFfmpegTranscoder>;
export using IDicomToolkitAdapterPtr = SharedPtr<IDicomToolkitAdapter>;
export using RoutingRulePtr = SharedPtr<RoutingRule>;

// Configuration structures using semantic aliases
export struct DicomServerConfig {
    HostAddress m_host;
    PortNo m_port;
    String m_calling_aet;
    String m_called_aet;
    Timeout m_timeout{Seconds{30}};
};

export struct ProcessingConfig {
    FilePath m_storage_path;
    FilePath m_temp_path;
    Bool m_enable_transcoding = true;
    Vector<String> m_supported_formats = {"PNG", "JPEG", "MP4"};
};

export struct GatewayConfig {
    DicomServerConfig m_dicom_server;
    ProcessingConfig m_processing;
    UInt32 m_max_concurrent_studies = 10;
    Timeout m_cleanup_interval{Seconds{300}};
};

// C++23 std::expected-based error handling
export template<typename T>
using Expected = std::expected<T, ErrorMessage>;

// Helper functions for std::expected
export template<typename T>
constexpr Expected<T> make_success(T&& value) noexcept {
    return Expected<T>{std::forward<T>(value)};
}

export constexpr Expected<std::monostate> make_success() noexcept {
    return Expected<std::monostate>{};
}

export template<typename T>
constexpr Expected<T> make_error(ErrorMessage error) noexcept {
    return std::unexpected{std::move(error)};
}

export template<typename T>
constexpr Expected<T> make_error(StringView error) noexcept {
    return std::unexpected{ErrorMessage{error}};
}

// Enums and processing structures
export enum class RoutingDecisionKind {
    STORE_LOCAL,
    FORWARD_TO_PACS,
    TRANSCODE,
    REJECT
};

export struct RoutingDecision {
    RoutingDecisionKind m_kind;
    String m_destination; // e.g., PACS AE Title, or local storage path
    String m_reason;
};

export struct ProcessingContext {
    StudyInstanceUID m_study_instance_uid;
    PatientID m_patient_id;
    PatientName m_patient_name;
    AccessionNumber m_accession_number;
    Modality m_modality;
    ReferringPhysician m_referring_physician;
    Timestamp m_received_time;
    FilePath m_storage_path;
    Vector<String> m_metadata;
};

export struct RoutingRule {
    String m_name;
    String m_description;
    StdFunction<Bool(const DcmDataset*)> m_condition;
    RoutingDecisionKind m_decision;
    Vector<String> m_parameters;
};

} // namespace dicom_gateway

module;

#include <string>
#include <string_view>
#include <vector>
#include <memory>
#include <functional>
#include <utility>
#include <map>
#include <set>
#include <optional>
#include <atomic>
#include <mutex>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <charconv>
#include <filesystem>

export module types;

export namespace dicom_types {

// Primitive type aliases
export using Size = std::size_t;  // Container and array sizes
export using Count = std::size_t;  // Item counters
export using OperationCount = std::size_t;  // Operation counters
export using Int8 = int8_t;
export using UInt8 = uint8_t;
export using Int16 = int16_t;
export using UInt16 = uint16_t;
export using Int32 = int32_t;
export using UInt32 = uint32_t;
export using Int64 = int64_t;
export using UInt64 = uint64_t;

// Semantic aliases for primitive types
export using Bool = bool;
export using Int = int;
export using Float = float;
export using Double = double;
export using Char = char;
export using Byte = unsigned char;

// Standard library type aliases
export using String = std::string;
export using StringView = std::string_view;
export template<typename T>
using Vector = std::vector<T>;

export template<typename T>
using UniquePtr = std::unique_ptr<T>;

export template<typename T>
using SharedPtr = std::shared_ptr<T>;

export template<typename T>
using WeakPtr = std::weak_ptr<T>;

export template<typename T>
using Optional = std::optional<T>;

export template<typename R, typename... Args>
using StdFunction = std::function<R(Args...)>;

export template<typename K, typename V>
using Map = std::map<K, V>;

export template<typename T>
using Set = std::set<T>;

export template<typename T1, typename T2>
using Pair = std::pair<T1, T2>;

// Concurrency and threading
export template<typename T>
using Atomic = std::atomic<T>;

export using Mutex = std::mutex;
export using JThread = std::jthread;
export using StopToken = std::stop_token;

// Time-related aliases
export using Timestamp = std::chrono::system_clock::time_point;
export using Duration = std::chrono::duration<double>;
export using Seconds = std::chrono::seconds;
export using Milliseconds = std::chrono::milliseconds;
export using Minutes = std::chrono::minutes;
export using Hours = std::chrono::hours;

// Network and protocol aliases
export using Url = String;
export using HostAddress = String;
export using PortNo = UInt16;
export using Timeout = Seconds;

// DICOM semantic string aliases
export using PatientId = String;
export using StudyInstanceUID = String;
export using SeriesInstanceUID = String;
export using SOPInstanceUID = String;
export using AccessionNumber = String;
export using Modality = String;
export using PatientName = String;
export using InstitutionName = String;
export using StudyDate = String;
export using SeriesDate = String;
export using AETitle = String;

// Configuration semantic aliases
export using HostAddress = String;
export using Username = String;
export using Password = String;
export using DatabasePath = String;
export using LogFilePath = String;
export using ConfigFilePath = String;
export using TempDirectoryPath = String;
export using StorageDirectoryPath = String;

// Network and protocol aliases
export using Url = String;
export using PortNo = UInt16;
export using Timeout = Seconds;

// File system aliases
export using FilePath = std::filesystem::path;

} // namespace dicom_types

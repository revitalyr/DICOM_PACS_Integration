#pragma once

#include "../common/Types.h"
#include "DicomToolkitAdapter.h"
#include <memory>
#include <functional>
#include <thread>
#include <atomic>

namespace dicom_gateway {

// Callback types for async operations
using StoreCallback = std::function<void(const Result<bool>&)>;
using FindCallback = std::function<void(const Result<std::vector<std::unique_ptr<DcmDataset>>>&)>;
using MoveCallback = std::function<void(const Result<bool>&)>;

// DICOM client for network operations
class DicomClient {
public:
    explicit DicomClient(std::unique_ptr<IDicomToolkitAdapter> adapter);
    ~DicomClient();
    
    // Configuration
    void configure(const DicomServerConfig& config);
    
    // Connection management
    Result<bool> connect();
    Result<void> disconnect();
    bool is_connected() const;
    
    // Synchronous operations
    Result<bool> store_dataset(const DcmDataset* dataset);
    Result<std::vector<std::unique_ptr<DcmDataset>>> find_studies(const DcmDataset* query);
    Result<bool> move_study(const std::string& study_uid, const std::string& destination);
    Result<bool> echo();
    
    // Asynchronous operations
    void store_dataset_async(const DcmDataset* dataset, StoreCallback callback);
    void find_studies_async(const DcmDataset* query, FindCallback callback);
    void move_study_async(const std::string& study_uid, const std::string& destination, MoveCallback callback);
    
    // Status and monitoring
    struct Statistics {
        uint64_t operations_sent = 0;
        uint64_t operations_completed = 0;
        uint64_t operations_failed = 0;
        std::chrono::milliseconds total_operation_time{0};
        std::chrono::milliseconds average_operation_time{0};
    };
    
    Statistics get_statistics() const;
    void reset_statistics();
    
private:
    struct Impl;
    std::unique_ptr<Impl> pimpl_;
    
    // Async operation handling
    void start_async_worker();
    void stop_async_worker();
    void async_worker_loop();
    
    // Operation wrappers
    Result<bool> perform_store_operation(const DcmDataset* dataset);
    Result<std::vector<std::unique_ptr<DcmDataset>>> perform_find_operation(const DcmDataset* query);
    Result<bool> perform_move_operation(const std::string& study_uid, const std::string& destination);
    Result<bool> perform_echo_operation();
};

// Factory for creating DICOM clients
class DicomClientFactory {
public:
    static std::unique_ptr<DicomClient> create_dcmtk_client(const DicomServerConfig& config);
    static std::unique_ptr<DicomClient> create_mock_client(); // For testing
};

} // namespace dicom_gateway

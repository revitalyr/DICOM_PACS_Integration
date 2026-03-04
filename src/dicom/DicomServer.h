#pragma once

#include "../common/Types.h"
#include "DicomToolkitAdapter.h"
#include <memory>
#include <functional>
#include <thread>
#include <atomic>
#include <mutex>

namespace dicom_gateway {

// Server event callbacks
using StoreRequestCallback = std::function<Result<bool>(std::unique_ptr<DcmDataset>)>;
using AssociationCallback = std::function<void(const std::string& calling_aet)>;

// DICOM server for receiving studies
class DicomServer {
public:
    explicit DicomServer(std::unique_ptr<IDicomToolkitAdapter> adapter);
    ~DicomServer();
    
    // Configuration
    void configure(const DicomServerConfig& config);
    
    // Server lifecycle
    Result<bool> start();
    Result<void> stop();
    bool is_running() const;
    
    // Callback registration
    void set_store_request_callback(StoreRequestCallback callback);
    void set_association_established_callback(AssociationCallback callback);
    void set_association_terminated_callback(AssociationCallback callback);
    
    // Server statistics
    struct ServerStatistics {
        uint64_t associations_received = 0;
        uint64_t associations_accepted = 0;
        uint64_t associations_rejected = 0;
        uint64_t store_requests_received = 0;
        uint64_t store_requests_completed = 0;
        uint64_t store_requests_failed = 0;
        std::chrono::milliseconds total_uptime{0};
        std::string last_error;
    };
    
    ServerStatistics get_statistics() const;
    void reset_statistics();
    
private:
    struct Impl;
    std::unique_ptr<Impl> pimpl_;
    
    // Server loop
    void server_loop();
    void handle_association();
    void handle_store_request();
    
    // Callback storage
    StoreRequestCallback store_callback_;
    AssociationCallback association_established_callback_;
    AssociationCallback association_terminated_callback_;
    
    // Thread management
    std::unique_ptr<std::thread> server_thread_;
    std::atomic<bool> should_stop_{false};
    mutable std::mutex stats_mutex_;
    ServerStatistics stats_;
};

// Factory for creating DICOM servers
class DicomServerFactory {
public:
    static std::unique_ptr<DicomServer> create_dcmtk_server(const DicomServerConfig& config);
    static std::unique_ptr<DicomServer> create_mock_server(); // For testing
};

} // namespace dicom_gateway

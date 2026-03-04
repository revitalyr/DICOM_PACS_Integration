#include "common/Logger.h"
#include "common/Types.h"
#include "dicom/DicomClient.h"
#include "dicom/DicomServer.h"
#include "pacs/OrthancConnector.h"
#include "processing/StudyRouter.h"
#include "processing/ValidationRules.h"
#include "media/FfmpegTranscoder.h"
#include "networking/ClientServerSession.h"

#include <iostream>
#include <memory>
#include <signal.h>
#include <thread>
#include <chrono>

using namespace dicom_gateway;

// Global flag for graceful shutdown
std::atomic<bool> g_shutdown_requested{false};

void signal_handler(int signal) {
    LOG_INFO_FMT("Received signal %d, initiating graceful shutdown", signal);
    g_shutdown_requested = true;
}

class DicomGatewayApplication {
public:
    DicomGatewayApplication() = default;
    ~DicomGatewayApplication() = default;
    
    bool initialize(const GatewayConfig& config) {
        LOG_INFO("Initializing DICOM Gateway Application");
        
        config_ = config;
        
        // Initialize logger
        Logger::instance().set_level(LogLevel::INFO);
        Logger::instance().enable_console(true);
        Logger::instance().set_file("dicom_gateway.log");
        
        // Initialize components
        try {
            // DICOM toolkit adapter
            auto adapter = DicomAdapterFactory::create_dcmtk_adapter();
            if (!adapter) {
                LOG_ERROR("Failed to create DICOM toolkit adapter");
                return false;
            }
            
            // DICOM client
            dicom_client_ = DicomClientFactory::create_dcmtk_client(config.dicom_server);
            if (!dicom_client_) {
                LOG_ERROR("Failed to create DICOM client");
                return false;
            }
            
            // DICOM server
            dicom_server_ = DicomServerFactory::create_dcmtk_server(config.dicom_server);
            if (!dicom_server_) {
                LOG_ERROR("Failed to create DICOM server");
                return false;
            }
            
            // Orthanc connector
            orthanc_connector_ = OrthancConnectorFactory::create_connector(config.orthanc);
            if (!orthanc_connector_) {
                LOG_ERROR("Failed to create Orthanc connector");
                return false;
            }
            
            // Study router
            study_router_ = StudyRouterFactory::create_default_router();
            if (!study_router_) {
                LOG_ERROR("Failed to create study router");
                return false;
            }
            
            // Validation rules
            validation_rules_ = std::make_unique<ValidationRules>();
            validation_rules_->load_clinical_rules();
            
            // FFmpeg transcoder
            ffmpeg_transcoder_ = FfmpegTranscoderFactory::create_transcoder();
            if (!ffmpeg_transcoder_) {
                LOG_ERROR("Failed to create FFmpeg transcoder");
                return false;
            }
            
            // Session manager
            session_manager_ = std::make_unique<SessionManager>();
            
            // Setup callbacks
            setup_callbacks();
            
            LOG_INFO("All components initialized successfully");
            return true;
            
        } catch (const std::exception& e) {
            LOG_ERROR_FMT("Exception during initialization: %s", e.what());
            return false;
        }
    }
    
    bool start() {
        LOG_INFO("Starting DICOM Gateway Application");
        
        try {
            // Test Orthanc connection
            auto connection_result = orthanc_connector_->test_connection();
            if (connection_result.is_error()) {
                LOG_ERROR_FMT("Orthanc connection test failed: %s", connection_result.error().c_str());
                return false;
            }
            LOG_INFO("Orthanc connection test successful");
            
            // Start DICOM server
            auto server_result = dicom_server_->start();
            if (server_result.is_error()) {
                LOG_ERROR_FMT("Failed to start DICOM server: %s", server_result.error().c_str());
                return false;
            }
            LOG_INFO("DICOM server started successfully");
            
            // Connect to remote DICOM server (if configured)
            if (!config_.dicom_server.host.empty() && config_.dicom_server.host != "0.0.0.0") {
                auto client_result = dicom_client_->connect();
                if (client_result.is_error()) {
                    LOG_WARNING_FMT("Failed to connect to remote DICOM server: %s", client_result.error().c_str());
                } else {
                    LOG_INFO("Connected to remote DICOM server");
                }
            }
            
            running_ = true;
            LOG_INFO("DICOM Gateway Application started successfully");
            return true;
            
        } catch (const std::exception& e) {
            LOG_ERROR_FMT("Exception during startup: %s", e.what());
            return false;
        }
    }
    
    void run() {
        LOG_INFO("DICOM Gateway Application is running");
        
        while (running_ && !g_shutdown_requested) {
            try {
                // Process any pending operations
                process_pending_operations();
                
                // Perform health checks
                perform_health_checks();
                
                // Cleanup temporary files
                cleanup_temp_files();
                
                // Sleep for a short interval
                std::this_thread::sleep_for(std::chrono::seconds(1));
                
            } catch (const std::exception& e) {
                LOG_ERROR_FMT("Exception in main loop: %s", e.what());
                std::this_thread::sleep_for(std::chrono::seconds(5));
            }
        }
        
        LOG_INFO("Main loop terminated");
    }
    
    void shutdown() {
        LOG_INFO("Shutting down DICOM Gateway Application");
        
        running_ = false;
        
        try {
            // Disconnect DICOM client
            if (dicom_client_) {
                dicom_client_->disconnect();
                LOG_INFO("DICOM client disconnected");
            }
            
            // Stop DICOM server
            if (dicom_server_) {
                dicom_server_->stop();
                LOG_INFO("DICOM server stopped");
            }
            
            // Cleanup sessions
            if (session_manager_) {
                session_manager_->disconnect_all_sessions();
                LOG_INFO("All sessions disconnected");
            }
            
            LOG_INFO("DICOM Gateway Application shutdown complete");
            
        } catch (const std::exception& e) {
            LOG_ERROR_FMT("Exception during shutdown: %s", e.what());
        }
    }
    
    void print_statistics() const {
        LOG_INFO("=== DICOM Gateway Statistics ===");
        
        if (dicom_client_) {
            auto client_stats = dicom_client_->get_statistics();
            LOG_INFO_FMT("DICOM Client - Sent: %zu, Completed: %zu, Failed: %zu", 
                        client_stats.operations_sent, client_stats.operations_completed, client_stats.operations_failed);
        }
        
        if (dicom_server_) {
            auto server_stats = dicom_server_->get_statistics();
            LOG_INFO_FMT("DICOM Server - Associations: %zu received, %zu accepted, %zu rejected",
                        server_stats.associations_received, server_stats.associations_accepted, server_stats.associations_rejected);
        }
        
        if (orthanc_connector_) {
            auto orthanc_stats = orthanc_connector_->get_statistics();
            LOG_INFO_FMT("Orthanc - Requests: %zu sent, %zu successful, %zu failed",
                        orthanc_stats.requests_sent, orthanc_stats.requests_successful, orthanc_stats.requests_failed);
        }
        
        if (study_router_) {
            auto router_stats = study_router_->get_statistics();
            LOG_INFO_FMT("Study Router - Evaluated: %zu, Accepted: %zu, Rejected: %zu",
                        router_stats.studies_evaluated, router_stats.studies_accepted, router_stats.studies_rejected);
        }
        
        if (ffmpeg_transcoder_) {
            auto transcoder_stats = ffmpeg_transcoder_->get_statistics();
            LOG_INFO_FMT("FFmpeg Transcoder - Attempted: %zu, Completed: %zu, Failed: %zu",
                        transcoder_stats.transcodes_attempted, transcoder_stats.transcodes_completed, transcoder_stats.transcodes_failed);
        }
        
        LOG_INFO("=== End Statistics ===");
    }
    
private:
    GatewayConfig config_;
    bool running_ = false;
    
    std::unique_ptr<DicomClient> dicom_client_;
    std::unique_ptr<DicomServer> dicom_server_;
    std::unique_ptr<OrthancConnector> orthanc_connector_;
    std::unique_ptr<StudyRouter> study_router_;
    std::unique_ptr<ValidationRules> validation_rules_;
    std::unique_ptr<FfmpegTranscoder> ffmpeg_transcoder_;
    std::unique_ptr<SessionManager> session_manager_;
    
    void setup_callbacks() {
        // Setup DICOM server callbacks
        if (dicom_server_) {
            dicom_server_->set_store_request_callback([this](std::unique_ptr<DcmDataset> dataset) -> Result<bool> {
                return handle_store_request(std::move(dataset));
            });
            
            dicom_server_->set_association_established_callback([this](const std::string& calling_aet) {
                LOG_INFO_FMT("Association established with: %s", calling_aet.c_str());
            });
        }
    }
    
    Result<bool> handle_store_request(std::unique_ptr<DcmDataset> dataset) {
        try {
            LOG_INFO("Processing DICOM store request");
            
            // Validate dataset
            auto validation_result = validation_rules_->validate_all(dataset.get());
            if (validation_result.is_error() || !validation_result.value()) {
                LOG_ERROR("Dataset validation failed");
                return Result<bool>::error("Dataset validation failed");
            }
            
            // Route study
            ProcessingContext context;
            auto routing_result = study_router_->evaluate_study(dataset.get(), context);
            if (routing_result.is_error()) {
                LOG_ERROR_FMT("Study routing failed: %s", routing_result.error().c_str());
                return Result<bool>::error("Study routing failed");
            }
            
            auto decision = routing_result.value();
            LOG_INFO_FMT("Routing decision: %d", static_cast<int>(decision));
            
            // Process based on routing decision
            switch (decision) {
                case RoutingDecision::STORE_LOCAL:
                    return store_locally(dataset.get(), context);
                    
                case RoutingDecision::FORWARD_TO_PACS:
                    return forward_to_pacs(dataset.get(), context);
                    
                case RoutingDecision::TRANSCODE:
                    return transcode_and_store(dataset.get(), context);
                    
                case RoutingDecision::REJECT:
                    LOG_WARNING("Study rejected by routing rules");
                    return Result<bool>::error("Study rejected");
                    
                default:
                    return Result<bool>::error("Unknown routing decision");
            }
            
        } catch (const std::exception& e) {
            LOG_ERROR_FMT("Exception in store request handler: %s", e.what());
            return Result<bool>::error("Internal server error");
        }
    }
    
    Result<bool> store_locally(DcmDataset* dataset, const ProcessingContext& context) {
        // Implementation for local storage
        LOG_INFO("Storing study locally");
        return Result<bool>::success(true);
    }
    
    Result<bool> forward_to_pacs(DcmDataset* dataset, const ProcessingContext& context) {
        // Implementation for forwarding to PACS
        LOG_INFO("Forwarding study to PACS");
        if (dicom_client_) {
            return dicom_client_->store_dataset(dataset);
        }
        return Result<bool>::error("DICOM client not available");
    }
    
    Result<bool> transcode_and_store(DcmDataset* dataset, const ProcessingContext& context) {
        // Implementation for transcoding
        LOG_INFO("Transcoding and storing study");
        // This would involve FFmpeg transcoding pipeline
        return Result<bool>::success(true);
    }
    
    void process_pending_operations() {
        // Process any pending operations
    }
    
    void perform_health_checks() {
        // Perform periodic health checks
    }
    
    void cleanup_temp_files() {
        // Cleanup temporary files
    }
};

int main(int argc, char* argv[]) {
    // Setup signal handlers
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    
    LOG_INFO("DICOM Gateway Application starting");
    
    try {
        // Create application
        DicomGatewayApplication app;
        
        // Configuration (in real implementation, this would come from config file)
        GatewayConfig config;
        config.dicom_server.host = "0.0.0.0";
        config.dicom_server.port = 11112;
        config.dicom_server.calling_aet = "GATEWAY";
        config.dicom_server.called_aet = "ORTHANC";
        
        config.orthanc.url = "http://localhost:8042";
        config.orthanc.username = "orthanc";
        config.orthanc.password = "orthanc";
        
        config.processing.storage_path = "./storage";
        config.processing.temp_path = "./temp";
        config.processing.enable_transcoding = true;
        
        // Initialize and start
        if (!app.initialize(config)) {
            LOG_ERROR("Failed to initialize application");
            return 1;
        }
        
        if (!app.start()) {
            LOG_ERROR("Failed to start application");
            return 1;
        }
        
        // Run main loop
        app.run();
        
        // Print statistics before shutdown
        app.print_statistics();
        
        // Shutdown
        app.shutdown();
        
        LOG_INFO("DICOM Gateway Application terminated normally");
        return 0;
        
    } catch (const std::exception& e) {
        LOG_ERROR_FMT("Unhandled exception: %s", e.what());
        return 1;
    }
}

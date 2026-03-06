#include <future>
#include <signal.h>
#include <thread>
#include <filesystem>
#include <print>
#include <atomic>  // Add for std::atomic

// Import modules (all standard headers available through common)
import common;
import logger;    // Import logger module for Logger class
import logging;   // Import logging module for LOG_INFO and other functions
import dicom_toolkit_adapter;
import dicom_client;
import dicom_server;
import orthanc_connector;
import study_router;
import validation_rules;
// import ffmpeg_transcoder;  // Temporarily disabled due to MSVC ICE
// import session_manager;    // Temporarily disabled due to MSVC ICE

using namespace dicom_gateway;

// Global variable for tests
namespace testing {
IDicomToolkitAdapter* g_mock_adapter_for_filters = nullptr;
}

// Global shutdown flag
std::atomic<bool> g_shutdown_requested{false};

void signal_handler(int sig) {
    // Only atomics are safe in signal handlers
    (void)sig; // Suppress unused parameter warning
    g_shutdown_requested.store(true);
}

class DicomGatewayApplication {
public:
    DicomGatewayApplication() = default;
    
    bool initialize(const GatewayConfig& config) {
        LOG_INFO("Initializing DICOM Gateway Application");
        
        m_config = config;
        
        // Configure logger
        dicom_logs::Logger::instance().set_level(dicom_logs::Logger::LogLevel::INFO);
        dicom_logs::Logger::instance().enable_console(true);
        dicom_logs::Logger::instance().enable_file(true, "dicom_gateway.log");
        
        try {
            // Initialize components through factories
            m_dicom_client = DicomClientFactory::create(config.m_dicom_server);
            m_dicom_server = DicomServerFactory::create(config.m_dicom_server);
            
            // OrthancConfig is no longer part of GatewayConfig, create it separately
            OrthancConfig orthanc_config;
            orthanc_config.m_host = "localhost";
            orthanc_config.m_port = 8042;
            orthanc_config.m_username = "orthanc";
            orthanc_config.m_password = "orthanc";
            m_orthanc_connector = OrthancConnectorFactory::create(orthanc_config);
            
            m_study_router = StudyRouterFactory::create_default_router();
            
            if (!m_dicom_client || !m_dicom_server || !m_orthanc_connector || !m_study_router) {
                LOG_ERROR("Failed to initialize core components");
                return false;
            }
            
            m_validation_rules = make_unique<ValidationRules>();
            m_validation_rules->load_clinical_rules();
            
            // Temporarily commented out due to missing ffmpeg_transcoder
            // m_ffmpeg_transcoder = FfmpegTranscoderFactory::create();
            
            LOG_INFO("All components initialized successfully");
            return true;
            
        } catch (const Exception& e) {
            LOG_ERROR_FMT("Exception during initialization: {}", e.what());
            return false;
        }
    }
    
    bool start() {
        LOG_INFO("Starting DICOM Gateway Application");
        
        auto connection_result = m_orthanc_connector->test_connection();
        if (!connection_result.has_value()) {
            LOG_ERROR_FMT("Orthanc connection test failed: {}", connection_result.error());
            // May be non-critical error, continue working
        }

        auto server_result = m_dicom_server->start();
        if (!server_result.has_value()) {
            LOG_ERROR_FMT("Failed to start DICOM server: {}", server_result.error());
            return false;
        }
        
        // Test connection with PACS using C-ECHO
        if (!m_config.m_dicom_server.m_host.empty() && m_config.m_dicom_server.m_host != "0.0.0.0") {
            auto client_result = m_dicom_client->echo();
            if (!client_result.has_value()) {
                LOG_WARNING_FMT("Could not verify connection to remote PACS via C-ECHO: {}", client_result.error());
            } else {
                LOG_INFO("Successfully verified connection to remote PACS via C-ECHO.");
            }
        }
        
        m_running = true;
        return true;
    }
    
    void run() {
        while (m_running && !g_shutdown_requested.load()) {
            try {
                // Main loop can perform periodic tasks, e.g., cleanup
                cleanup_temp_files();
                
                // Pause to avoid CPU load
                std::this_thread::sleep_for(Seconds(5));
            } catch (const std::exception& e) {
                LOG_ERROR_FMT("Main loop error: {}", e.what());
                std::this_thread::sleep_for(Seconds(1));
            }
        }
    }

    void shutdown() {
        LOG_INFO("Shutting down...");
        m_running = false;
        if (m_dicom_server) {
            m_dicom_server->stop();
        }
        // Client has no state that needs to be closed
    }

    void print_statistics() const {
        LOG_INFO("=== Statistics Reported ===");
        if (m_orthanc_connector) {
            auto stats = m_orthanc_connector->get_statistics();
            LOG_INFO_FMT("Orthanc - Sent: {}, Success: {}, Failed: {}", stats.m_requests_sent, stats.m_requests_successful, stats.m_requests_failed);
        }
        if (m_study_router) {
            auto stats = m_study_router->get_statistics();
            LOG_INFO_FMT("Router - Evaluated: {}, Accepted: {}, Rejected: {}", stats.studies_evaluated, stats.studies_accepted, stats.studies_rejected);
        }
    }

private:
    GatewayConfig m_config;
    bool m_running = false;
    
    IDicomClientPtr m_dicom_client;
    IDicomServerPtr m_dicom_server;
    IOrthancConnectorPtr m_orthanc_connector;
    UniquePtr<StudyRouter> m_study_router;
    UniquePtr<ValidationRules> m_validation_rules;
    IFfmpegTranscoderPtr m_ffmpeg_transcoder;

    void cleanup_temp_files() noexcept {
        try {
            const auto& temp_path = m_config.m_processing.m_temp_path;
            if (!temp_path.empty() && std::filesystem::exists(temp_path)) {
                for (const auto& entry : std::filesystem::directory_iterator(temp_path)) {
                    // Here you can add logic for deleting old files
                    (void)entry; // Suppress warning
                }
            }
        } catch (const std::exception& e) {
            LOG_ERROR_FMT("Error during temp file cleanup: {}", e.what());
        }
    }
};

int main(int argc, char* argv[]) {
    (void)argc; (void)argv; // Suppress unused parameter warnings
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    
    DicomGatewayApplication app;
    
    // Fill configuration with default values for demonstration
    GatewayConfig config; 
    config.m_dicom_server.m_port = 11112;
    config.m_dicom_server.m_called_aet = "GATEWAY";
    config.m_dicom_server.m_calling_aet = "ANYSCU";
    config.m_processing.m_storage_path = "d:/dicom_storage";
    config.m_processing.m_temp_path = "d:/dicom_temp";


    if (app.initialize(config) && app.start()) {
        app.run();
    }
    
    app.print_statistics();
    app.shutdown();
    
    LOG_INFO("Gateway shutdown complete.");
    return 0;
}

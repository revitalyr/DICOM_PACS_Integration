#pragma once

#include "../common/Types.h"
#include <memory>
#include <string>
#include <vector>
#include <functional>
#include <map>

namespace dicom_gateway {

// Orthanc REST API response structure
struct OrthancResponse {
    int status_code;
    std::string body;
    std::map<std::string, std::string> headers;
    bool is_success() const { return status_code >= 200 && status_code < 300; }
};

// Study information from Orthanc
struct OrthancStudyInfo {
    std::string id;
    std::string patient_id;
    std::string patient_name;
    std::string study_instance_uid;
    std::string study_date;
    std::string study_time;
    std::string accession_number;
    int series_count;
    int instance_count;
};

// Series information from Orthanc
struct OrthancSeriesInfo {
    std::string id;
    std::string study_id;
    std::string series_instance_uid;
    std::string modality;
    std::string series_description;
    int instance_count;
};

// Connector for Orthanc PACS system
class OrthancConnector {
public:
    explicit OrthancConnector(const OrthancConfig& config);
    ~OrthancConnector();
    
    // Connection management
    Result<bool> test_connection();
    Result<std::string> get_system_info();
    
    // Study operations
    Result<std::vector<OrthancStudyInfo>> find_studies(const std::string& patient_id = "");
    Result<OrthancStudyInfo> get_study_info(const std::string& study_id);
    Result<std::vector<OrthancSeriesInfo>> get_study_series(const std::string& study_id);
    
    // Instance operations
    Result<ByteArray> get_instance_pixel_data(const std::string& instance_id);
    Result<std::string> get_instance_dicom_json(const std::string& instance_id);
    Result<ByteArray> get_instance_dicom_file(const std::string& instance_id);
    
    // Storage operations
    Result<std::string> store_dicom_file(const ByteArray& dicom_data);
    Result<std::string> store_dicom_file(const std::string& filepath);
    Result<bool> delete_study(const std::string& study_id);
    Result<bool> delete_series(const std::string& series_id);
    Result<bool> delete_instance(const std::string& instance_id);
    
    // Query operations (C-FIND equivalent)
    Result<std::vector<OrthancStudyInfo>> query_studies(const std::map<std::string, std::string>& filters);
    Result<std::vector<OrthancSeriesInfo>> query_series(const std::string& study_id, const std::map<std::string, std::string>& filters);
    
    // Modality operations
    Result<bool> echo_modality(const std::string& modality);
    Result<bool> query_modality(const std::string& modality, int level, const std::map<std::string, std::string>& filters);
    
    // Statistics and monitoring
    struct Statistics {
        uint64_t requests_sent = 0;
        uint64_t requests_successful = 0;
        uint64_t requests_failed = 0;
        std::chrono::milliseconds total_request_time{0};
        std::chrono::milliseconds average_request_time{0};
        std::string last_error;
    };
    
    Statistics get_statistics() const;
    void reset_statistics();
    
private:
    struct Impl;
    std::unique_ptr<Impl> pimpl_;
    
    // HTTP operations
    OrthancResponse http_get(const std::string& path);
    OrthancResponse http_post(const std::string& path, const std::string& body);
    OrthancResponse http_put(const std::string& path, const std::string& body);
    OrthancResponse http_delete(const std::string& path);
    
    // Helper methods
    std::string build_url(const std::string& path) const;
    std::map<std::string, std::string> get_default_headers() const;
    Result<OrthancStudyInfo> parse_study_info(const std::string& json);
    Result<OrthancSeriesInfo> parse_series_info(const std::string& json);
    void update_statistics(bool success, std::chrono::milliseconds duration);
};

// Factory for creating Orthanc connectors
class OrthancConnectorFactory {
public:
    static std::unique_ptr<OrthancConnector> create_connector(const OrthancConfig& config);
    static std::unique_ptr<OrthancConnector> create_mock_connector(); // For testing
};

} // namespace dicom_gateway

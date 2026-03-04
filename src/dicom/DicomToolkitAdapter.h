#pragma once

#include "../common/Types.h"
#include <memory>
#include <vector>
#include <string>

// Forward declarations for DCMTK types to avoid direct dependency
namespace dcmtk {
    namespace dcmdata {
        class DcmDataset;
        class DcmFileFormat;
    }
    namespace dcmnet {
        class DcmAssociation;
        class T_DIMSE_Message;
    }
}

using DcmDataset = dcmtk::dcmdata::DcmDataset;

namespace dicom_gateway {

// Abstract interface for DICOM operations - enables mocking and migration
class IDicomToolkitAdapter {
public:
    virtual ~IDicomToolkitAdapter() = default;
    
    // Dataset operations
    virtual Result<std::unique_ptr<DcmDataset>> load_dataset(const std::string& filepath) = 0;
    virtual Result<std::string> get_string_value(const DcmDataset* dataset, const std::string& tag) = 0;
    virtual Result<void> set_string_value(DcmDataset* dataset, const std::string& tag, const std::string& value) = 0;
    virtual Result<ByteArray> get_pixel_data(const DcmDataset* dataset) = 0;
    virtual Result<void> save_dataset(const DcmDataset* dataset, const std::string& filepath) = 0;
    
    // Network operations
    virtual Result<bool> establish_association(const DicomServerConfig& config) = 0;
    virtual Result<void> release_association() = 0;
    virtual Result<bool> send_c_store(const DcmDataset* dataset) = 0;
    virtual Result<std::vector<DcmDataset*>> send_c_find(const DcmDataset* query) = 0;
    virtual Result<bool> send_c_move(const std::string& study_uid, const std::string& destination) = 0;
    virtual Result<bool> send_c_echo() = 0;
    
    // Validation
    virtual Result<bool> validate_dataset(const DcmDataset* dataset) = 0;
    virtual Result<std::string> get_sop_class_uid(const DcmDataset* dataset) = 0;
    virtual Result<std::string> get_study_instance_uid(const DcmDataset* dataset) = 0;
    virtual Result<std::string> get_series_instance_uid(const DcmDataset* dataset) = 0;
    virtual Result<std::string> get_sop_instance_uid(const DcmDataset* dataset) = 0;
};

// DCMTK implementation
class DicomToolkitAdapter : public IDicomToolkitAdapter {
public:
    DicomToolkitAdapter();
    ~DicomToolkitAdapter() override;
    
    // Dataset operations
    Result<std::unique_ptr<DcmDataset>> load_dataset(const std::string& filepath) override;
    Result<std::string> get_string_value(const DcmDataset* dataset, const std::string& tag) override;
    Result<void> set_string_value(DcmDataset* dataset, const std::string& tag, const std::string& value) override;
    Result<ByteArray> get_pixel_data(const DcmDataset* dataset) override;
    Result<void> save_dataset(const DcmDataset* dataset, const std::string& filepath) override;
    
    // Network operations
    Result<bool> establish_association(const DicomServerConfig& config) override;
    Result<void> release_association() override;
    Result<bool> send_c_store(const DcmDataset* dataset) override;
    Result<std::vector<DcmDataset*>> send_c_find(const DcmDataset* query) override;
    Result<bool> send_c_move(const std::string& study_uid, const std::string& destination) override;
    Result<bool> send_c_echo() override;
    
    // Validation
    Result<bool> validate_dataset(const DcmDataset* dataset) override;
    Result<std::string> get_sop_class_uid(const DcmDataset* dataset) override;
    Result<std::string> get_study_instance_uid(const DcmDataset* dataset) override;
    Result<std::string> get_series_instance_uid(const DcmDataset* dataset) override;
    Result<std::string> get_sop_instance_uid(const DcmDataset* dataset) override;
    
private:
    struct Impl;
    std::unique_ptr<Impl> pimpl_;
    
    // Helper methods - forward declarations to avoid DCMTK dependency in header
    void* convert_string_to_tag(const std::string& tag_str);
    Result<void> check_dcmtk_error(void* condition, const std::string& operation);
};

// Factory for creating adapters (useful for migration)
class DicomAdapterFactory {
public:
    static std::unique_ptr<IDicomToolkitAdapter> create_dcmtk_adapter();
    // Future: static std::unique_ptr<IDicomToolkitAdapter> create_new_toolkit_adapter();
};

} // namespace dicom_gateway

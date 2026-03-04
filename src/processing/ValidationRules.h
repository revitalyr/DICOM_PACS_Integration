#pragma once

#include "../common/Types.h"
#include "../dicom/DicomToolkitAdapter.h"
#include <memory>
#include <vector>
#include <string>
#include <map>
#include <functional>

namespace dicom_gateway {

// Validation rule interface
class IValidationRule {
public:
    virtual ~IValidationRule() = default;
    virtual Result<bool> validate(const DcmDataset* dataset) = 0;
    virtual std::string get_rule_name() const = 0;
    virtual std::string get_error_message() const = 0;
};

// Specific validation rules
class RequiredTagsRule : public IValidationRule {
public:
    explicit RequiredTagsRule(const std::vector<std::string>& required_tags);
    Result<bool> validate(const DcmDataset* dataset) override;
    std::string get_rule_name() const override { return "RequiredTags"; }
    std::string get_error_message() const override { return error_message_; }
    
private:
    std::vector<std::string> required_tags_;
    std::string error_message_;
};

class ModalityRule : public IValidationRule {
public:
    explicit ModalityRule(const std::vector<std::string>& allowed_modalities);
    Result<bool> validate(const DcmDataset* dataset) override;
    std::string get_rule_name() const override { return "Modality"; }
    std::string get_error_message() const override { return error_message_; }
    
private:
    std::vector<std::string> allowed_modalities_;
    std::string error_message_;
};

class PatientIDRule : public IValidationRule {
public:
    explicit PatientIDRule(const std::string& pattern = "");
    Result<bool> validate(const DcmDataset* dataset) override;
    std::string get_rule_name() const override { return "PatientID"; }
    std::string get_error_message() const override { return error_message_; }
    
private:
    std::string pattern_;
    std::string error_message_;
    bool pattern_is_regex_;
};

class StudyDateRule : public IValidationRule {
public:
    explicit StudyDateRule(const std::string& date_range = "");
    Result<bool> validate(const DcmDataset* dataset) override;
    std::string get_rule_name() const override { return "StudyDate"; }
    std::string get_error_message() const override { return error_message_; }
    
private:
    std::string date_range_;
    std::string error_message_;
    bool validate_date_format(const std::string& date) const;
    bool is_date_in_range(const std::string& date) const;
};

class FileSizeRule : public IValidationRule {
public:
    explicit FileSizeRule(size_t max_size_bytes);
    Result<bool> validate(const DcmDataset* dataset) override;
    std::string get_rule_name() const override { return "FileSize"; }
    std::string get_error_message() const override { return error_message_; }
    
private:
    size_t max_size_bytes_;
    std::string error_message_;
};

class CharacterSetRule : public IValidationRule {
public:
    explicit CharacterSetRule(const std::vector<std::string>& allowed_charsets);
    Result<bool> validate(const DcmDataset* dataset) override;
    std::string get_rule_name() const override { return "CharacterSet"; }
    std::string get_error_message() const override { return error_message_; }
    
private:
    std::vector<std::string> allowed_charsets_;
    std::string error_message_;
};

// Validation rules engine
class ValidationRules {
public:
    ValidationRules();
    ~ValidationRules();
    
    // Rule management
    void add_rule(std::unique_ptr<IValidationRule> rule);
    void remove_rule(const std::string& rule_name);
    void clear_rules();
    
    // Validation
    Result<bool> validate_all(const DcmDataset* dataset);
    Result<bool> validate_rule(const DcmDataset* dataset, const std::string& rule_name);
    
    // Rule presets
    void load_basic_rules();
    void load_clinical_rules();
    void load_research_rules();
    void load_custom_rules(const std::map<std::string, std::string>& config);
    
    // Statistics
    struct ValidationStatistics {
        uint64_t validations_performed = 0;
        uint64_t validations_passed = 0;
        uint64_t validations_failed = 0;
        std::map<std::string, uint64_t> rule_failures;
        std::map<std::string, std::string> last_errors;
    };
    
    ValidationStatistics get_statistics() const;
    void reset_statistics();
    
    // Error reporting
    std::vector<std::string> get_validation_errors(const DcmDataset* dataset);
    std::string get_validation_summary(const DcmDataset* dataset);
    
private:
    struct Impl;
    std::unique_ptr<Impl> pimpl_;
    
    void update_statistics(bool passed, const std::string& rule_name, const std::string& error);
};

// Factory for validation rules
class ValidationRuleFactory {
public:
    static std::unique_ptr<IValidationRule> create_required_tags_rule(const std::vector<std::string>& tags);
    static std::unique_ptr<IValidationRule> create_modality_rule(const std::vector<std::string>& modalities);
    static std::unique_ptr<IValidationRule> create_patient_id_rule(const std::string& pattern);
    static std::unique_ptr<IValidationRule> create_study_date_rule(const std::string& date_range);
    static std::unique_ptr<IValidationRule> create_file_size_rule(size_t max_size);
    static std::unique_ptr<IValidationRule> create_character_set_rule(const std::vector<std::string>& charsets);
    static std::unique_ptr<IValidationRule> create_custom_rule(const std::string& name, std::function<Result<bool>(const DcmDataset*)> validator);
};

} // namespace dicom_gateway

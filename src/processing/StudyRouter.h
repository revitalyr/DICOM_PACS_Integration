#pragma once

#include "../common/Types.h"
#include "../dicom/DicomToolkitAdapter.h"
#include <memory>
#include <vector>
#include <functional>
#include <map>

namespace dicom_gateway {

// Routing rule for study processing
struct RoutingRule {
    std::string name;
    std::string description;
    std::function<bool(const DcmDataset*)> condition;
    RoutingDecision decision;
    std::map<std::string, std::string> parameters;
};

// Processing context for a study
struct ProcessingContext {
    std::string study_instance_uid;
    std::string patient_id;
    std::string patient_name;
    std::string accession_number;
    std::string modality;
    std::string referring_physician;
    Timestamp received_time;
    std::filesystem::path storage_path;
    std::map<std::string, std::string> metadata;
};

// Study router for validation and routing decisions
class StudyRouter {
public:
    StudyRouter();
    ~StudyRouter();
    
    // Rule management
    void add_routing_rule(std::unique_ptr<RoutingRule> rule);
    void remove_routing_rule(const std::string& rule_name);
    void clear_routing_rules();
    std::vector<std::string> get_rule_names() const;
    
    // Processing pipeline
    Result<RoutingDecision> evaluate_study(const DcmDataset* dataset, ProcessingContext& context);
    Result<bool> process_study(const DcmDataset* dataset, ProcessingContext& context);
    
    // Validation
    Result<bool> validate_required_tags(const DcmDataset* dataset);
    Result<bool> validate_study_completeness(const ProcessingContext& context);
    Result<bool> validate_patient_data(const DcmDataset* dataset);
    
    // Built-in routing conditions
    static std::function<bool(const DcmDataset*)> create_modality_filter(const std::vector<std::string>& allowed_modalities);
    static std::function<bool(const DcmDataset*)> create_patient_filter(const std::string& patient_id_pattern);
    static std::function<bool(const DcmDataset*)> create_study_date_filter(const std::string& date_range);
    static std::function<bool(const DcmDataset*)> create_institution_filter(const std::string& institution_name);
    static std::function<bool(const DcmDataset*)> create_custom_filter(const std::string& tag, const std::string& value_pattern);
    
    // Statistics
    struct RouterStatistics {
        uint64_t studies_evaluated = 0;
        uint64_t studies_accepted = 0;
        uint64_t studies_rejected = 0;
        uint64_t studies_forwarded = 0;
        uint64_t studies_transcoded = 0;
        std::map<std::string, uint64_t> rule_matches;
        std::map<RoutingDecision, uint64_t> decision_counts;
        std::string last_error;
    };
    
    RouterStatistics get_statistics() const;
    void reset_statistics();
    
private:
    struct Impl;
    std::unique_ptr<Impl> pimpl_;
    
    // Helper methods
    Result<ProcessingContext> create_processing_context(const DcmDataset* dataset);
    Result<bool> apply_routing_decision(RoutingDecision decision, const ProcessingContext& context);
    void update_statistics(RoutingDecision decision, const std::string& rule_name);
    std::string extract_tag_value(const DcmDataset* dataset, const std::string& tag);
};

// Factory for creating study routers
class StudyRouterFactory {
public:
    static std::unique_ptr<StudyRouter> create_default_router();
    static std::unique_ptr<StudyRouter> create_testing_router(); // For unit tests
};

} // namespace dicom_gateway

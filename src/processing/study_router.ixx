module;

#include <dcmtk/dcmdata/dcdatset.h>

export module study_router;

import common;
import logging;

export namespace dicom_gateway {

export class StudyRouter {
public:
    struct RouterStatistics {
        Count studies_evaluated{0};
        Count studies_accepted{0};
        Count studies_rejected{0};
    };

    StudyRouter() noexcept;
    ~StudyRouter() noexcept;

    // Rule management
    void add_routing_rule(UniquePtr<RoutingRule> rule) noexcept;
    void remove_routing_rule(StringView rule_name) noexcept;
    void clear_routing_rules() noexcept;
    [[nodiscard]] Vector<String> get_rule_names() const noexcept;

    // Main processing pipeline
    [[nodiscard]] Expected<RoutingDecision> evaluate_study(const DcmDataset* dataset, ProcessingContext& context) noexcept;
    [[nodiscard]] Expected<Bool> process_study(const DcmDataset* dataset, ProcessingContext& context) noexcept;

    // Validation helpers
    [[nodiscard]] Expected<Bool> validate_required_tags(const DcmDataset* dataset) noexcept;
    [[nodiscard]] Expected<Bool> validate_study_completeness(const ProcessingContext& context) noexcept;
    [[nodiscard]] Expected<Bool> validate_patient_data(const DcmDataset* dataset) noexcept;

    // Statistics
    [[nodiscard]] RouterStatistics get_statistics() const noexcept;
    void reset_statistics() noexcept;

    // Factory methods for filters (static)
    [[nodiscard]] static StdFunction<Bool(const DcmDataset*)> create_modality_filter(const Vector<String>& modalities);
    [[nodiscard]] static StdFunction<Bool(const DcmDataset*)> create_patient_filter(const String& patient_name_glob);
    [[nodiscard]] static StdFunction<Bool(const DcmDataset*)> create_study_date_filter(const String& date_range);
    [[nodiscard]] static StdFunction<Bool(const DcmDataset*)> create_institution_filter(const String& institution_name);
    [[nodiscard]] static StdFunction<Bool(const DcmDataset*)> create_custom_filter(const String& tag, const String& value_glob);
    [[nodiscard]] static StdFunction<Bool(const DcmDataset*)> create_custom_filter(const String& tag, const String& value_glob, const String& value_glob2);

private:
    struct Impl;
    UniquePtr<Impl> pimpl_;
};

export class StudyRouterFactory {
public:
    [[nodiscard]] static UniquePtr<StudyRouter> create_default_router() noexcept;
    [[nodiscard]] static UniquePtr<StudyRouter> create_testing_router() noexcept;
};

} // namespace dicom_gateway

// --- IMPLEMENTATION ---

namespace dicom_gateway {

// PIMPL idiom: implementation structure definition
struct StudyRouter::Impl {
    Vector<UniquePtr<RoutingRule>> m_rules;
    RouterStatistics m_stats;
    mutable Mutex m_mutex;
};

// Constructor and destructor definitions required for unique_ptr with PIMPL
StudyRouter::StudyRouter() noexcept
    : pimpl_(make_unique<Impl>()) {}

inline StudyRouter::~StudyRouter() noexcept = default;

// Implementation of statistics getter method
StudyRouter::RouterStatistics StudyRouter::get_statistics() const noexcept {
    LockGuard lock(pimpl_->m_mutex);
    return pimpl_->m_stats;
}

// Implementation of add_routing_rule method
void StudyRouter::add_routing_rule(UniquePtr<RoutingRule> rule) noexcept {
    if (!rule) {
        LOG_WARNING("Attempted to add null routing rule");
        return;
    }
    
    LockGuard lock(pimpl_->m_mutex);
    pimpl_->m_rules.push_back(std::move(rule));
    LOG_INFO_FMT("Added routing rule: {}", pimpl_->m_rules.back()->m_name);
}

// Implementation of remove_routing_rule method
void StudyRouter::remove_routing_rule(StringView rule_name) noexcept {
    LockGuard lock(pimpl_->m_mutex);
    
    auto it = std::remove_if(pimpl_->m_rules.begin(), pimpl_->m_rules.end(),
        [rule_name](const UniquePtr<RoutingRule>& rule) {
            return rule && rule->m_name == rule_name;
        });
    
    if (it != pimpl_->m_rules.end()) {
        size_t removed_count = std::distance(it, pimpl_->m_rules.end());
        pimpl_->m_rules.erase(it, pimpl_->m_rules.end());
        LOG_INFO_FMT("Removed {} routing rule(s) matching: {}", removed_count, rule_name);
    } else {
        LOG_WARNING_FMT("Routing rule not found: {}", rule_name);
    }
}

// Implementation of clear_routing_rules method
void StudyRouter::clear_routing_rules() noexcept {
    LockGuard lock(pimpl_->m_mutex);
    size_t count = pimpl_->m_rules.size();
    pimpl_->m_rules.clear();
    LOG_INFO_FMT("Cleared {} routing rules", count);
}

// Implementation of get_rule_names method
Vector<String> StudyRouter::get_rule_names() const noexcept {
    LockGuard lock(pimpl_->m_mutex);
    Vector<String> names;
    names.reserve(pimpl_->m_rules.size());
    
    for (const auto& rule : pimpl_->m_rules) {
        if (rule) {
            names.push_back(rule->m_name);
        }
    }
    
    return names;
}

// Implementation of reset_statistics method
void StudyRouter::reset_statistics() noexcept {
    pimpl_->m_stats = RouterStatistics{};
    LOG_INFO("Router statistics reset");
}

// Implementation of factory method
UniquePtr<StudyRouter> StudyRouterFactory::create_default_router() noexcept {
    // In real application, complex logic for router creation and configuration
    return make_unique<StudyRouter>();
}

// Stub for second factory method to avoid future linking errors
UniquePtr<StudyRouter> StudyRouterFactory::create_testing_router() noexcept {
    return make_unique<StudyRouter>();
}

// Implementation of evaluate_study method
Expected<RoutingDecision> StudyRouter::evaluate_study(const DcmDataset* dataset, ProcessingContext& context) noexcept {
    if (!dataset) {
        return make_error<RoutingDecision>(StringView{"Dataset is null"});
    }
    
    LockGuard lock(pimpl_->m_mutex);
    
    // Update statistics
    pimpl_->m_stats.studies_evaluated++;
    
    // Check each rule in order of addition
    for (const auto& rule : pimpl_->m_rules) {
        if (!rule) {
            continue;
        }
        
        try {
            // Check rule condition
            if (rule->m_condition && rule->m_condition(dataset)) {
                // Rule matched, create decision
                RoutingDecision decision;
                decision.m_kind = rule->m_decision;
                decision.m_destination = rule->m_parameters.empty() ? "" : rule->m_parameters[0];
                decision.m_reason = std::format("Rule '{}' matched", rule->m_name);
                
                // Update statistics
                if (rule->m_decision == RoutingDecisionKind::REJECT) {
                    pimpl_->m_stats.studies_rejected++;
                } else {
                    pimpl_->m_stats.studies_accepted++;
                }
                
                LOG_INFO_FMT("Study {} evaluated by rule '{}': {}", 
                           context.m_study_instance_uid, rule->m_name, decision.m_reason);
                
                return decision;
            }
        } catch (const std::exception& e) {
            LOG_ERROR_FMT("Error evaluating rule '{}': {}", rule->m_name, e.what());
            // Continue with next rule
        }
    }
    
    // No rule matched - use default decision
    RoutingDecision default_decision;
    default_decision.m_kind = RoutingDecisionKind::STORE_LOCAL;
    default_decision.m_destination = "";
    default_decision.m_reason = "No rules matched - using default action";
    
    pimpl_->m_stats.studies_accepted++;
    
    LOG_INFO_FMT("Study {} evaluated with default action: {}", 
               context.m_study_instance_uid, default_decision.m_reason);
    
    return default_decision;
}

// Implementation of process_study method
Expected<Bool> StudyRouter::process_study(const DcmDataset* dataset, ProcessingContext& context) noexcept {
    if (!dataset) {
        return make_error<Bool>(StringView{"Dataset is null"});
    }
    
    // First evaluate the study
    auto decision_result = evaluate_study(dataset, context);
    if (!decision_result.has_value()) {
        return make_error<Bool>(decision_result.error());
    }
    
    const auto& decision = decision_result.value();
    
    try {
        switch (decision.m_kind) {
            case RoutingDecisionKind::STORE_LOCAL:
                LOG_INFO_FMT("Storing study {} locally", context.m_study_instance_uid);
                // TODO: Implement local storage
                return true;
                
            case RoutingDecisionKind::FORWARD_TO_PACS:
                LOG_INFO_FMT("Forwarding study {} to PACS: {}", 
                           context.m_study_instance_uid, decision.m_destination);
                // TODO: Implement PACS forwarding
                return true;
                
            case RoutingDecisionKind::TRANSCODE:
                LOG_INFO_FMT("Transcoding study {} to: {}", 
                           context.m_study_instance_uid, decision.m_destination);
                // TODO: Implement transcoding
                return true;
                
            case RoutingDecisionKind::REJECT:
                LOG_WARNING_FMT("Study {} rejected: {}", 
                              context.m_study_instance_uid, decision.m_reason);
                return false;
                
            default:
                return make_error<Bool>(StringView{std::format("Unknown routing decision kind")});
        }
    } catch (const std::exception& e) {
        return make_error<Bool>(StringView{std::format("Error processing study {}: {}", 
                                    context.m_study_instance_uid, e.what())});
    }
}

// Implementation of validate_required_tags method
Expected<Bool> StudyRouter::validate_required_tags(const DcmDataset* dataset) noexcept {
    if (!dataset) {
        return make_error<Bool>(StringView{"Dataset is null"});
    }
    
    // TODO: Implement required DICOM tags validation
    // For example: PatientID, StudyInstanceUID, SeriesInstanceUID, SOPInstanceUID
    
    LOG_DEBUG("Validating required DICOM tags");
    return true;
}

// Implementation of validate_study_completeness method
Expected<Bool> StudyRouter::validate_study_completeness(const ProcessingContext& context) noexcept {
    // TODO: Implement study completeness validation
    // For example: check number of series, images, etc.
    
    LOG_DEBUG_FMT("Validating study completeness for: {}", StringView{context.m_study_instance_uid});
    return true;
}

// Implementation of validate_patient_data method
Expected<Bool> StudyRouter::validate_patient_data(const DcmDataset* dataset) noexcept {
    if (!dataset) {
        return make_error<Bool>(StringView{"Dataset is null"});
    }
    
    // TODO: Implement patient data validation
    // For example: check name format, ID, etc.
    
    LOG_DEBUG("Validating patient data");
    return true;
}

// Implementation of static filter methods
StdFunction<Bool(const DcmDataset*)> StudyRouter::create_modality_filter(const Vector<String>& modalities) {
    (void)modalities;
    return [](const DcmDataset*) { return false; };
}

StdFunction<Bool(const DcmDataset*)> StudyRouter::create_patient_filter(const String& patient_name_glob) {
    (void)patient_name_glob;
    return [](const DcmDataset*) { return false; };
}

StdFunction<Bool(const DcmDataset*)> StudyRouter::create_study_date_filter(const String& date_range) {
    (void)date_range;
    return [](const DcmDataset*) { return false; };
}

StdFunction<Bool(const DcmDataset*)> StudyRouter::create_institution_filter(const String& institution_name) {
    (void)institution_name;
    return [](const DcmDataset*) { return false; };
}

StdFunction<Bool(const DcmDataset*)> StudyRouter::create_custom_filter(const String& tag_path, const String& value_pattern) {
    (void)tag_path; (void)value_pattern;
    return [](const DcmDataset*) { return false; };
}

} // namespace dicom_gateway
module;

#include <dcmtk/dcmdata/dcdatset.h>

export module validation_rules;

import common;
import logging;
import dicom_toolkit_adapter;

// Forward declaration for global mock adapter used for testing validation rules.
// This allows testing validation logic without full dependency on DICOM toolkit.
// Actual mock object is defined and set in test suite.
namespace testing {
    extern dicom_gateway::IDicomToolkitAdapter* g_mock_adapter_for_filters;
}

export namespace dicom_gateway {

export class IValidationRule {
public:
    virtual ~IValidationRule() = default;

    // DcmDataset is imported as a type alias from 'common' module
    [[nodiscard]] virtual Expected<Bool> validate(const DcmDataset* dataset) = 0;

    [[nodiscard]] virtual StringView get_rule_name() const noexcept = 0;
    [[nodiscard]] virtual ErrorMessage get_error_message() const noexcept = 0;
};

export class RequiredTagsRule : public IValidationRule {
public:
    explicit RequiredTagsRule(Vector<StringView> required_tags) noexcept;
    [[nodiscard]] Expected<Bool> validate(const DcmDataset* dataset) override;
    StringView get_rule_name() const noexcept override;
    ErrorMessage get_error_message() const noexcept override;
private:
    Vector<String> m_required_tags_storage;
    Vector<StringView> m_required_tags;
    String m_error_message;
};

export class ModalityRule : public IValidationRule {
public:
    explicit ModalityRule(Vector<StringView> allowed_modalities) noexcept;
    [[nodiscard]] Expected<Bool> validate(const DcmDataset* dataset) override;
    StringView get_rule_name() const noexcept override;
    ErrorMessage get_error_message() const noexcept override;
private:
    Vector<String> m_allowed_modalities_storage;
    Vector<StringView> m_allowed_modalities;
    String m_error_message;
};

export class PatientIDRule : public IValidationRule {
public:
    explicit PatientIDRule(StringView pattern = "") noexcept;
    [[nodiscard]] Expected<Bool> validate(const DcmDataset* dataset) override;
    StringView get_rule_name() const noexcept override;
    ErrorMessage get_error_message() const noexcept override;
private:
    String m_pattern_storage;
    StringView m_pattern;
    String m_error_message;
    bool m_pattern_is_regex;
};

export class StudyDateRule : public IValidationRule {
public:
    explicit StudyDateRule(StringView date_range = "") noexcept;
    [[nodiscard]] Expected<Bool> validate(const DcmDataset* dataset) override;
    StringView get_rule_name() const noexcept override;
    ErrorMessage get_error_message() const noexcept override;
private:
    String m_date_range_storage;
    StringView m_date_range;
    String m_error_message;
    bool validate_date_format(StringView date) const noexcept;
    bool is_date_in_range(StringView date) const noexcept;
};

export class ValidationRules {
public:
    ValidationRules() noexcept;
    ~ValidationRules() noexcept;

    void load_clinical_rules() noexcept;
    void add_rule(UniquePtr<IValidationRule> rule) noexcept;
    [[nodiscard]] Expected<Bool> validate_all(const DcmDataset* dataset) noexcept;
private:
    struct Impl;
    UniquePtr<Impl> m_pimpl;
};

// --- IMPLEMENTATION ---

// Implementation for ValidationRules (PIMPL pattern)
struct ValidationRules::Impl {
    Vector<UniquePtr<IValidationRule>> m_rules;
};

namespace testing {
    // Define global pointer that was declared as extern.
    dicom_gateway::IDicomToolkitAdapter* g_mock_adapter_for_filters = nullptr;
}

// This helper function extracts tag value. In test environment it uses mock adapter.
Expected<String> get_tag_value(const DcmDataset* dataset, StringView tag) {
    // In real scenario DicomToolkitAdapter instance will be available here
    // (e.g., through dependency injection or service locator).
    if (testing::g_mock_adapter_for_filters) {
        // get_string_value method should be part of IDicomToolkitAdapter interface
        return testing::g_mock_adapter_for_filters->get_string_value(dataset, String(tag));
    }
    return std::unexpected(ErrorMessage("Production DicomToolkitAdapter not available for validation rules."));
}

// RequiredTagsRule implementation
RequiredTagsRule::RequiredTagsRule(Vector<StringView> required_tags) noexcept
    : m_required_tags_storage(required_tags.begin(), required_tags.end()) {
    for (const auto& tag_str : m_required_tags_storage) {
        m_required_tags.push_back(tag_str);
    }
}

Expected<Bool> RequiredTagsRule::validate(const DcmDataset* dataset) {
    if (!dataset) return std::unexpected(ErrorMessage("Dataset is null."));
    
    auto check_tag = [&](const auto& tag) -> bool {
        auto result = get_tag_value(dataset, tag);
        if (!result.has_value()) {
            m_error_message = std::format("Missing or invalid tag: {}. Error: {}", tag, result.error());
            return false;
        }
        return true;
    };

    return std::ranges::all_of(m_required_tags, check_tag);
}

StringView RequiredTagsRule::get_rule_name() const noexcept { return "RequiredTagsRule"; }
ErrorMessage RequiredTagsRule::get_error_message() const noexcept { return m_error_message; }

// ModalityRule implementation
ModalityRule::ModalityRule(Vector<StringView> allowed_modalities) noexcept
    : m_allowed_modalities_storage(allowed_modalities.begin(), allowed_modalities.end()) {
    for (const auto& mod_str : m_allowed_modalities_storage) {
        m_allowed_modalities.push_back(mod_str);
    }
}

Expected<Bool> ModalityRule::validate(const DcmDataset* dataset) {
    if (!dataset) return std::unexpected(ErrorMessage("Dataset is null."));
    auto result = get_tag_value(dataset, "0008,0060"); // Modality
    if (result.has_value()) {
        if (std::ranges::contains(m_allowed_modalities, result.value())) {
            return true;
        }
        m_error_message = std::format("Modality '{}' is not allowed.", result.value());
        return false;
    }
    m_error_message = "Modality tag (0008,0060) not found or invalid.";
    return false;
}

StringView ModalityRule::get_rule_name() const noexcept { return "ModalityRule"; }
ErrorMessage ModalityRule::get_error_message() const noexcept { return m_error_message; }

// PatientIDRule implementation
PatientIDRule::PatientIDRule(StringView pattern) noexcept
    : m_pattern_storage(pattern), m_pattern(m_pattern_storage), m_pattern_is_regex(!pattern.empty()) {}

Expected<Bool> PatientIDRule::validate(const DcmDataset* dataset) {
    if (!dataset) return std::unexpected(ErrorMessage("Dataset is null."));
    auto result = get_tag_value(dataset, "0010,0020"); // Patient ID
    if (result.has_value()) {
        if (m_pattern_is_regex) {
            // Simplified pattern matching. For real regex should use <regex>
            if (result.value().find(m_pattern) != String::npos) {
                return true;
            }
            m_error_message = std::format("Patient ID '{}' does not match pattern '{}'.", result.value(), m_pattern);
            return false;
        }
        return true; // If pattern not specified, any ID is considered valid
    }
    m_error_message = "Patient ID tag (0010,0020) not found or invalid.";
    return false;
}

StringView PatientIDRule::get_rule_name() const noexcept { return "PatientIDRule"; }
ErrorMessage PatientIDRule::get_error_message() const noexcept { return m_error_message; }

// StudyDateRule implementation
StudyDateRule::StudyDateRule(StringView date_range) noexcept
    : m_date_range_storage(date_range), m_date_range(m_date_range_storage) {}

Expected<Bool> StudyDateRule::validate(const DcmDataset* dataset) {
    if (!dataset) return std::unexpected(ErrorMessage("Dataset is null."));
    auto result = get_tag_value(dataset, "0008,0020"); // Study Date
    if (result.has_value()) {
        if (m_date_range.empty()) return true; // Date range not specified
        if (is_date_in_range(result.value())) {
            return true;
        }
        m_error_message = std::format("Study Date '{}' is not within range '{}'.", result.value(), m_date_range);
        return false;
    }
    m_error_message = "Study Date tag (0008,0020) not found or invalid.";
    return false;
}

StringView StudyDateRule::get_rule_name() const noexcept { return "StudyDateRule"; }
ErrorMessage StudyDateRule::get_error_message() const noexcept { return m_error_message; }

bool StudyDateRule::validate_date_format(StringView date) const noexcept {
    return date.length() == 8 && std::ranges::all_of(date, [](unsigned char c){ return std::isdigit(c); });
}

bool StudyDateRule::is_date_in_range(StringView date) const noexcept {
    if (!validate_date_format(date)) return false;
    if (m_date_range.length() != 17 || m_date_range[8] != '-') return false;
    StringView start_date = m_date_range.substr(0, 8);
    StringView end_date = m_date_range.substr(9, 8);
    return date >= start_date && date <= end_date;
}

// ValidationRules implementation
ValidationRules::ValidationRules() noexcept 
    : m_pimpl(dicom_gateway::make_unique<ValidationRules::Impl>()) 
{}

inline ValidationRules::~ValidationRules() noexcept = default;

void ValidationRules::load_clinical_rules() noexcept {
    LOG_INFO("Loading standard clinical validation rules.");
    m_pimpl->m_rules.clear();
    m_pimpl->m_rules.push_back(dicom_gateway::make_unique<RequiredTagsRule>(Vector<StringView>{"0010,0010", "0010,0020", "0008,0060"}));
    m_pimpl->m_rules.push_back(dicom_gateway::make_unique<ModalityRule>(Vector<StringView>{"CT", "MR", "US", "XA"}));
}

void ValidationRules::add_rule(UniquePtr<IValidationRule> rule) noexcept {
    if(rule) {
        m_pimpl->m_rules.push_back(std::move(rule));
    }
}

Expected<Bool> ValidationRules::validate_all(const DcmDataset* dataset) noexcept {
    for (const auto& rule : m_pimpl->m_rules) {
        auto result = rule->validate(dataset);
        if (!result.has_value() || !result.value()) {
            ErrorMessage error = result.has_value() ? rule->get_error_message() : ErrorMessage{result.error()};
            LOG_WARNING_FMT("Validation failed for rule '{}': {}", rule->get_rule_name(), error);
            return std::unexpected(error);
        }
    }
    return true;
}

} // namespace dicom_gateway
#include <gtest/gtest.h>
#include <gmock/gmock.h>

import common;
import validation_rules;
import dicom_toolkit_adapter;

using namespace dicom_gateway;
using ::testing::_;
using ::testing::Return;
using ::testing::Invoke;

// Mock DICOM toolkit adapter for validation tests
// This version matches the actual IDicomToolkitAdapter interface
class MockDicomToolkitAdapter : public IDicomToolkitAdapter {
public:
    MOCK_METHOD(Expected<String>, get_string_value, (const DcmDataset* dataset, const String& tag_str), (override));
    MOCK_METHOD(Expected<void>, save_dataset, (DcmDataset* dataset, const FilePath& path), (override));
    MOCK_METHOD(DcmDatasetPtr, load_dataset, (const FilePath& path), (override));
};

// Test seam from validation_rules.ixx
namespace dicom_gateway::testing {
    extern IDicomToolkitAdapter* g_mock_adapter_for_filters;
}

class ValidationRulesTest : public ::testing::Test {
protected:
    void SetUp() override {
        m_validation_rules = make_unique<ValidationRules>();
        m_mock_adapter = make_unique<MockDicomToolkitAdapter>();
        dicom_gateway::testing::g_mock_adapter_for_filters = m_mock_adapter.get();
    }
    
    void TearDown() override {
        m_validation_rules.reset();
        m_mock_adapter.reset();
        dicom_gateway::testing::g_mock_adapter_for_filters = nullptr;
    }
    
    UniquePtr<ValidationRules> m_validation_rules;
    UniquePtr<MockDicomToolkitAdapter> m_mock_adapter;
};

TEST_F(ValidationRulesTest, LoadClinicalRules) {
    m_validation_rules->load_clinical_rules();
    
    // Test that validation rules are loaded
    auto result = m_validation_rules->validate_all(nullptr);
    // Should fail because dataset is null, but rules are loaded
    EXPECT_FALSE(result.has_value());
    EXPECT_EQ(result.error(), "Dataset is null.");
}

TEST_F(ValidationRulesTest, RequiredTagsRule_AllTagsPresent) {
    m_validation_rules->load_clinical_rules();
    
    // Mock all required tags as present
    EXPECT_CALL(*m_mock_adapter, get_string_value(_, "0010,0010"))
        .WillOnce(Return(make_success<String>("Test^Patient")));
    EXPECT_CALL(*m_mock_adapter, get_string_value(_, "0010,0020"))
        .WillOnce(Return(make_success<String>("PATIENT123")));
    EXPECT_CALL(*m_mock_adapter, get_string_value(_, "0008,0060"))
        .WillOnce(Return(make_success<String>("CT")));
    
    auto result = m_validation_rules->validate_all(nullptr);
    EXPECT_TRUE(result.has_value());
    EXPECT_TRUE(result.value());
}

TEST_F(ValidationRulesTest, RequiredTagsRule_MissingTag) {
    m_validation_rules->load_clinical_rules();
    
    // Mock Patient Name as missing
    EXPECT_CALL(*m_mock_adapter, get_string_value(_, "0010,0010"))
        .WillOnce(Return(make_error<String>(StringView{"Tag not found"})));
    
    auto result = m_validation_rules->validate_all(nullptr);
    EXPECT_FALSE(result.has_value());
    EXPECT_NE(result.error().find("Missing or invalid tag"), String::npos);
}

TEST_F(ValidationRulesTest, ModalityRule_AllowedModality) {
    m_validation_rules->load_clinical_rules();
    
    // Mock CT modality (allowed)
    EXPECT_CALL(*m_mock_adapter, get_string_value(_, "0010,0010"))
        .WillOnce(Return(make_success<String>("Test^Patient")));
    EXPECT_CALL(*m_mock_adapter, get_string_value(_, "0010,0020"))
        .WillOnce(Return(make_success<String>("PATIENT123")));
    EXPECT_CALL(*m_mock_adapter, get_string_value(_, "0008,0060"))
        .WillOnce(Return(make_success<String>("CT")));
    
    auto result = m_validation_rules->validate_all(nullptr);
    EXPECT_TRUE(result.has_value());
    EXPECT_TRUE(result.value());
}

TEST_F(ValidationRulesTest, ModalityRule_NotAllowedModality) {
    m_validation_rules->load_clinical_rules();
    
    // Mock XA modality (not in allowed list)
    EXPECT_CALL(*m_mock_adapter, get_string_value(_, "0010,0010"))
        .WillOnce(Return(make_success<String>("Test^Patient")));
    EXPECT_CALL(*m_mock_adapter, get_string_value(_, "0010,0020"))
        .WillOnce(Return(make_success<String>("PATIENT123")));
    EXPECT_CALL(*m_mock_adapter, get_string_value(_, "0008,0060"))
        .WillOnce(Return(make_success<String>("XA")));
    
    auto result = m_validation_rules->validate_all(nullptr);
    EXPECT_FALSE(result.has_value());
    EXPECT_NE(result.error().find("not allowed"), String::npos);
}

TEST_F(ValidationRulesTest, PatientIDRule_PatternMatch) {
    // Create a rule with pattern
    auto rule = make_unique<PatientIDRule>("PAT*");
    m_validation_rules->add_rule(std::move(rule));
    
    // Mock Patient ID matching pattern
    EXPECT_CALL(*m_mock_adapter, get_string_value(_, "0010,0020"))
        .WillOnce(Return(make_success<String>("PATIENT123")));
    
    auto result = m_validation_rules->validate_all(nullptr);
    EXPECT_TRUE(result.has_value());
    EXPECT_TRUE(result.value());
}

TEST_F(ValidationRulesTest, PatientIDRule_NoPatternMatch) {
    // Create a rule with pattern
    auto rule = make_unique<PatientIDRule>("PAT*");
    m_validation_rules->add_rule(std::move(rule));
    
    // Mock Patient ID not matching pattern
    EXPECT_CALL(*m_mock_adapter, get_string_value(_, "0010,0020"))
        .WillOnce(Return(make_success<String>("OTHER123")));
    
    auto result = m_validation_rules->validate_all(nullptr);
    EXPECT_FALSE(result.has_value());
    EXPECT_NE(result.error().find("does not match pattern"), String::npos);
}

TEST_F(ValidationRulesTest, StudyDateRule_ValidDateInRange) {
    // Create a rule with date range
    auto rule = make_unique<StudyDateRule>("20230101-20231231");
    m_validation_rules->add_rule(std::move(rule));
    
    // Mock study date in range
    EXPECT_CALL(*m_mock_adapter, get_string_value(_, "0008,0020"))
        .WillOnce(Return(make_success<String>("20230615")));
    
    auto result = m_validation_rules->validate_all(nullptr);
    EXPECT_TRUE(result.has_value());
    EXPECT_TRUE(result.value());
}

TEST_F(ValidationRulesTest, StudyDateRule_DateOutOfRange) {
    // Create a rule with date range
    auto rule = make_unique<StudyDateRule>("20230101-20231231");
    m_validation_rules->add_rule(std::move(rule));
    
    // Mock study date out of range
    EXPECT_CALL(*m_mock_adapter, get_string_value(_, "0008,0020"))
        .WillOnce(Return(make_success<String>("20240101")));
    
    auto result = m_validation_rules->validate_all(nullptr);
    EXPECT_FALSE(result.has_value());
    EXPECT_NE(result.error().find("not within range"), String::npos);
}

TEST_F(ValidationRulesTest, StudyDateRule_InvalidDateFormat) {
    // Create a rule with date range
    auto rule = make_unique<StudyDateRule>("20230101-20231231");
    m_validation_rules->add_rule(std::move(rule));
    
    // Mock invalid date format
    EXPECT_CALL(*m_mock_adapter, get_string_value(_, "0008,0020"))
        .WillOnce(Return(make_success<String>("2023-06-15")));
    
    auto result = m_validation_rules->validate_all(nullptr);
    EXPECT_FALSE(result.has_value());
    EXPECT_NE(result.error().find("not found or invalid"), String::npos);
}

TEST_F(ValidationRulesTest, MultipleRules_AllPass) {
    // Add multiple rules that should all pass
    auto required_rule = std::make_unique<RequiredTagsRule>(Vector<StringView>{"0010,0010"});
    auto modality_rule = std::make_unique<ModalityRule>(Vector<StringView>{"CT"});
    auto patient_rule = std::make_unique<PatientIDRule>("PAT*");
    
    m_validation_rules->add_rule(std::move(required_rule));
    m_validation_rules->add_rule(std::move(modality_rule));
    m_validation_rules->add_rule(std::move(patient_rule));
    
    // Mock all required values
    EXPECT_CALL(*m_mock_adapter, get_string_value(_, "0010,0010"))
        .WillOnce(Return(make_success<String>("PATIENT123")));
    EXPECT_CALL(*m_mock_adapter, get_string_value(_, "0008,0060"))
        .WillOnce(Return(make_success<String>("CT")));
    EXPECT_CALL(*m_mock_adapter, get_string_value(_, "0010,0020"))
        .WillOnce(Return(make_success<String>("PATIENT456")));
    
    auto result = m_validation_rules->validate_all(nullptr);
    EXPECT_TRUE(result.has_value());
    EXPECT_TRUE(result.value());
}

TEST_F(ValidationRulesTest, MultipleRules_OneFails) {
    // Add multiple rules where one will fail
    auto required_rule = std::make_unique<RequiredTagsRule>(Vector<StringView>{"0010,0010"});
    auto modality_rule = std::make_unique<ModalityRule>(Vector<StringView>{"CT"});
    
    m_validation_rules->add_rule(std::move(required_rule));
    m_validation_rules->add_rule(std::move(modality_rule));
    
    // Mock required tag as missing
    EXPECT_CALL(*m_mock_adapter, get_string_value(_, "0010,0010"))
        .WillOnce(Return(make_error<String>(StringView{"Tag not found"})));
    
    auto result = m_validation_rules->validate_all(nullptr);
    EXPECT_FALSE(result.has_value());
}

TEST_F(ValidationRulesTest, EmptyRules) {
    // Test with no rules - should pass
    auto result = m_validation_rules->validate_all(nullptr);
    EXPECT_TRUE(result.has_value());
    EXPECT_TRUE(result.value());
}

TEST_F(ValidationRulesTest, AddCustomRule) {
    // Create a custom rule that always passes
    class CustomRule : public IValidationRule {
    public:
        [[nodiscard]] Expected<Bool> validate(const DcmDataset* /*dataset*/) override {
            return true;
        }
        
        [[nodiscard]] StringView get_rule_name() const noexcept override {
            return "CustomRule";
        }
        
        [[nodiscard]] ErrorMessage get_error_message() const noexcept override {
            return "";
        }
    };
    
    auto custom_rule = std::make_unique<CustomRule>();
    m_validation_rules->add_rule(std::move(custom_rule));
    
    auto result = m_validation_rules->validate_all(nullptr);
    EXPECT_TRUE(result.has_value());
    EXPECT_TRUE(result.value());
}

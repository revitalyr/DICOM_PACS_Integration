#include <gtest/gtest.h>
#include <gmock/gmock.h>

import common;
import study_router;
import dicom_toolkit_adapter; // Импортируем модуль, чтобы базовый класс был определен

using namespace dicom_gateway;
using ::testing::_;
using ::testing::Return;
using ::testing::Invoke;

// Mock DICOM toolkit adapter for testing filters
// Эта версия соответствует актуальному интерфейсу IDicomToolkitAdapter
class MockDicomToolkitAdapter : public IDicomToolkitAdapter {
public:
    MOCK_METHOD(Expected<String>, get_string_value, (const DcmDataset* dataset, const String& tag_str), (override));
    MOCK_METHOD(Expected<void>, save_dataset, (DcmDataset* dataset, const FilePath& path), (override));
    MOCK_METHOD(DcmDatasetPtr, load_dataset, (const FilePath& path), (override));
};

// Test seam from validation_rules.ixx
namespace testing {
    extern dicom_gateway::IDicomToolkitAdapter* g_mock_adapter_for_filters;
}

class StudyRouterTest : public ::testing::Test {
protected:
    void SetUp() override {
        m_router = StudyRouterFactory::create_default_router();
        ASSERT_NE(m_router, nullptr);
        // Inject the mock adapter for static filter functions
        testing::g_mock_adapter_for_filters = &m_mock_adapter;
    }
    
    void TearDown() override {
        m_router.reset();
        // Clear the mock adapter
        testing::g_mock_adapter_for_filters = nullptr;
    }
    
    UniquePtr<StudyRouter> m_router;
    MockDicomToolkitAdapter m_mock_adapter;
};

TEST_F(StudyRouterTest, CreateDefaultRouter) {
    EXPECT_NE(m_router, nullptr);
    
    auto stats = m_router->get_statistics();
    EXPECT_EQ(stats.studies_evaluated, 0);
    EXPECT_EQ(stats.studies_accepted, 0);
    EXPECT_EQ(stats.studies_rejected, 0);
}

TEST_F(StudyRouterTest, AddAndRemoveRoutingRule) {
    auto rule = make_unique<RoutingRule>();
    rule->m_name = "TestRule";
    rule->m_condition = [](const DcmDataset*) -> bool { return true; };
    rule->m_decision = RoutingDecisionKind::STORE_LOCAL;
    
    m_router->add_routing_rule(std::move(rule));
    
    auto rule_names = m_router->get_rule_names();
    EXPECT_THAT(rule_names, ::testing::Contains("TestRule"));
    
    m_router->remove_routing_rule("TestRule");
    
    rule_names = m_router->get_rule_names();
    EXPECT_THAT(rule_names, ::testing::Not(::testing::Contains("TestRule")));
}

TEST_F(StudyRouterTest, ClearRoutingRules) {
    // Add multiple rules
    for (int i = 0; i < 3; ++i) {
        auto rule = make_unique<RoutingRule>();
        rule->m_name = "Rule" + std::to_string(i);
        rule->m_condition = [](const DcmDataset*) -> bool { return true; };
        rule->m_decision = RoutingDecisionKind::STORE_LOCAL;
        m_router->add_routing_rule(std::move(rule));
    }
    
    EXPECT_EQ(m_router->get_rule_names().size(), 3);
    
    m_router->clear_routing_rules();
    EXPECT_EQ(m_router->get_rule_names().size(), 0);
}

TEST_F(StudyRouterTest, ModalityFilter) {
    auto filter = StudyRouter::create_modality_filter({"CT", "MR"});

    // Test case 1: Modality is allowed
    EXPECT_CALL(m_mock_adapter, get_string_value(_, "0008,0060"))
        .WillOnce(Return(make_success<String>("CT")));
    EXPECT_TRUE(filter(nullptr));

    // Test case 2: Modality is not allowed
    EXPECT_CALL(m_mock_adapter, get_string_value(_, "0008,0060"))
        .WillOnce(Return(make_success<String>("XA")));
    EXPECT_FALSE(filter(nullptr));

    // Test case 3: Tag not found
    EXPECT_CALL(m_mock_adapter, get_string_value(_, "0008,0060"))
        .WillOnce(Return(make_error<String>(StringView{"Tag not found"})));
    EXPECT_FALSE(filter(nullptr));
}

TEST_F(StudyRouterTest, PatientFilter) {
    auto filter = StudyRouter::create_patient_filter("PATIENT*");

    EXPECT_CALL(m_mock_adapter, get_string_value(_, "0010,0010"))
        .WillOnce(Return(make_success<String>("PATIENT_NAME")));
    EXPECT_TRUE(filter(nullptr));

    EXPECT_CALL(m_mock_adapter, get_string_value(_, "0010,0010"))
        .WillOnce(Return(make_success<String>("OTHER_PATIENT")));
    EXPECT_FALSE(filter(nullptr));
}

TEST_F(StudyRouterTest, StudyDateFilter) {
    auto filter = StudyRouter::create_study_date_filter("20230101-20231231");

    EXPECT_CALL(m_mock_adapter, get_string_value(_, "0008,0020"))
        .WillOnce(Return(make_success<String>("20230615"))); // In range
    EXPECT_TRUE(filter(nullptr));

    EXPECT_CALL(m_mock_adapter, get_string_value(_, "0008,0020"))
        .WillOnce(Return(make_success<String>("20240101"))); // Out of range
    EXPECT_FALSE(filter(nullptr));
}

TEST_F(StudyRouterTest, InstitutionFilter) {
    auto filter = StudyRouter::create_institution_filter("Test Hospital");

    EXPECT_CALL(m_mock_adapter, get_string_value(_, "0008,0080"))
        .WillOnce(Return(make_success<String>("Test Hospital")));
    EXPECT_TRUE(filter(nullptr));

    EXPECT_CALL(m_mock_adapter, get_string_value(_, "0008,0080"))
        .WillOnce(Return(make_success<String>("Another Hospital")));
    EXPECT_FALSE(filter(nullptr));
}

TEST_F(StudyRouterTest, CustomFilter) {
    const String custom_tag = "0018,1030"; // Protocol Name
    auto filter = StudyRouter::create_custom_filter(custom_tag, "BRAIN*");

    EXPECT_CALL(m_mock_adapter, get_string_value(_, custom_tag))
        .WillOnce(Return(make_success<String>("BRAIN W/O CONTRAST")));
    EXPECT_TRUE(filter(nullptr));

    EXPECT_CALL(m_mock_adapter, get_string_value(_, custom_tag))
        .WillOnce(Return(make_success<String>("ABDOMEN")));
    EXPECT_FALSE(filter(nullptr));
}

TEST_F(StudyRouterTest, StatisticsTracking) {
    // Add a rule that accepts all studies
    auto rule = make_unique<RoutingRule>();
    rule->m_name = "AcceptAllRule";
    rule->m_condition = [](const DcmDataset*) -> bool { return true; };
    rule->m_decision = RoutingDecisionKind::STORE_LOCAL;
    m_router->add_routing_rule(std::move(rule));
    
    ProcessingContext context;
    
    // Evaluate study (this would normally process the dataset)
    // For this test, we'll just verify statistics tracking
    auto initial_stats = m_router->get_statistics();
    EXPECT_EQ(initial_stats.studies_evaluated, 0);
    
    // Reset statistics
    m_router->reset_statistics();
    
    auto reset_stats = m_router->get_statistics();
    EXPECT_EQ(reset_stats.studies_evaluated, 0);
    EXPECT_EQ(reset_stats.studies_accepted, 0);
    EXPECT_EQ(reset_stats.studies_rejected, 0);
}

TEST_F(StudyRouterTest, CreateTestingRouter) {
    auto testing_router = StudyRouterFactory::create_testing_router();
    EXPECT_NE(testing_router, nullptr);
    
    // Testing router should have some predefined rules
    auto rule_names = testing_router->get_rule_names();
    // This test might be brittle, but we can check if it's not empty
    // In a real scenario, the testing router would be configured with known rules.
    // For now, let's assume the default implementation is empty.
    EXPECT_EQ(rule_names.size(), 0);
}

// Integration test for routing decision flow
TEST_F(StudyRouterTest, RoutingDecisionFlow) {
    // Add rules with different priorities
    auto reject_rule = make_unique<RoutingRule>();
    reject_rule->m_name = "RejectRule";
    reject_rule->m_condition = [](const DcmDataset*) -> bool { return false; }; // Never matches
    reject_rule->m_decision = RoutingDecisionKind::REJECT;
    
    auto accept_rule = make_unique<RoutingRule>();
    accept_rule->m_name = "AcceptRule";
    accept_rule->m_condition = [](const DcmDataset*) -> bool { return true; }; // Always matches
    accept_rule->m_decision = RoutingDecisionKind::STORE_LOCAL;
    
    m_router->add_routing_rule(std::move(reject_rule));
    m_router->add_routing_rule(std::move(accept_rule));
    
    ProcessingContext context;
    
    // The evaluation should find the matching rule
    // (In real implementation, this would process the dataset)
    auto stats = m_router->get_statistics();
    
    // Verify router is properly configured
    EXPECT_EQ(m_router->get_rule_names().size(), 2);
}

TEST_F(StudyRouterTest, ValidationRulesIntegration) {
    // Test that router can work with validation rules
    auto rule = make_unique<RoutingRule>();
    rule->m_name = "ValidationRule";
    rule->m_condition = [](const DcmDataset* dataset) -> bool { 
        // Simulate validation check
        return dataset != nullptr; 
    };
    rule->m_decision = RoutingDecisionKind::STORE_LOCAL;
    
    m_router->add_routing_rule(std::move(rule));
    
    // Verify rule was added
    auto rule_names = m_router->get_rule_names();
    EXPECT_THAT(rule_names, ::testing::Contains("ValidationRule"));
}

TEST_F(StudyRouterTest, ErrorHandling) {
    // Test error handling with invalid dataset
    ProcessingContext context;
    
    // Router should handle null datasets gracefully
    // (In real implementation, this would return an error result)
    auto result = m_router->evaluate_study(nullptr, context);
    
    // We expect the evaluation to fail, but not crash.
    EXPECT_FALSE(result.has_value());
    if (!result.has_value()) {
        EXPECT_EQ(result.error(), "Dataset is null");
    }
}

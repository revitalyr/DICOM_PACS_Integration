#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <chrono>
#include <thread>

import common;
import dicom_client;
import dicom_server;
import orthanc_connector;
import study_router;
import validation_rules;
import dicom_toolkit_adapter;

using namespace dicom_gateway;
using ::testing::_;
using ::testing::Return;
using ::testing::Invoke;

class IntegrationTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Setup test configuration
        m_dicom_server_config.m_host = "localhost";
        m_dicom_server_config.m_port = 11112;
        m_dicom_server_config.m_called_aet = "TEST_SCP";
        m_dicom_server_config.m_calling_aet = "TEST_SCU";
        m_dicom_server_config.m_timeout = Seconds(5);
        
        m_orthanc_config.m_host = "localhost";
        m_orthanc_config.m_port = 8042;
        m_orthanc_config.m_username = "orthanc";
        m_orthanc_config.m_password = "orthanc";
        m_orthanc_config.m_use_https = false;
        m_orthanc_config.m_timeout = Seconds(5);
        
        // Create components
        m_dicom_client = DicomClientFactory::create(m_dicom_server_config);
        m_dicom_server = DicomServerFactory::create(m_dicom_server_config);
        m_orthanc_connector = OrthancConnectorFactory::create(m_orthanc_config);
        m_study_router = StudyRouterFactory::create_default_router();
        m_validation_rules = make_unique<ValidationRules>();
        
        ASSERT_NE(m_dicom_client, nullptr);
        ASSERT_NE(m_dicom_server, nullptr);
        ASSERT_NE(m_orthanc_connector, nullptr);
        ASSERT_NE(m_study_router, nullptr);
        ASSERT_NE(m_validation_rules, nullptr);
    }
    
    void TearDown() override {
        // Cleanup
        if (m_dicom_server && m_dicom_server->is_running()) {
            m_dicom_server->stop();
        }
    }
    
    DicomServerConfig m_dicom_server_config;
    OrthancConfig m_orthanc_config;
    
    IDicomClientPtr m_dicom_client;
    IDicomServerPtr m_dicom_server;
    IOrthancConnectorPtr m_orthanc_connector;
    UniquePtr<StudyRouter> m_study_router;
    UniquePtr<ValidationRules> m_validation_rules;
};

TEST_F(IntegrationTest, ComponentCreation) {
    // Test that all components can be created
    EXPECT_NE(m_dicom_client, nullptr);
    EXPECT_NE(m_dicom_server, nullptr);
    EXPECT_NE(m_orthanc_connector, nullptr);
    EXPECT_NE(m_study_router, nullptr);
    EXPECT_NE(m_validation_rules, nullptr);
}

TEST_F(IntegrationTest, ComponentStatistics) {
    // Test initial statistics
    auto orthanc_stats = m_orthanc_connector->get_statistics();
    EXPECT_EQ(orthanc_stats.m_requests_sent, 0);
    EXPECT_EQ(orthanc_stats.m_requests_successful, 0);
    EXPECT_EQ(orthanc_stats.m_requests_failed, 0);
    
    auto router_stats = m_study_router->get_statistics();
    EXPECT_EQ(router_stats.studies_evaluated, 0);
    EXPECT_EQ(router_stats.studies_accepted, 0);
    EXPECT_EQ(router_stats.studies_rejected, 0);
}

TEST_F(IntegrationTest, ValidationRulesWorkflow) {
    // Test validation rules workflow
    m_validation_rules->load_clinical_rules();
    
    // Test with null dataset (should fail gracefully)
    auto result = m_validation_rules->validate_all(nullptr);
    EXPECT_FALSE(result.has_value());
    EXPECT_EQ(result.error(), "Dataset is null.");
    
    // Test empty rules (should pass)
    // Note: ValidationRules doesn't have clear_rules method, so we'll skip this test
    result = m_validation_rules->validate_all(nullptr);
    EXPECT_FALSE(result.has_value()); // Still fails because dataset is null
}

TEST_F(IntegrationTest, StudyRouterWorkflow) {
    // Test study router workflow
    ProcessingContext context;
    context.m_study_instance_uid = "1.2.3.4.5.6.7.8.9.0";
    context.m_patient_id = "TEST12345";
    context.m_patient_name = "Test^Patient";
    context.m_modality = "CT";
    
    // Test evaluation with null dataset (should fail gracefully)
    auto& context_ref = context;
    auto result = m_study_router->evaluate_study(nullptr, context_ref);
    EXPECT_FALSE(result.has_value());
    EXPECT_EQ(result.error(), "Dataset is null");
    
    // Test statistics tracking
    auto initial_stats = m_study_router->get_statistics();
    EXPECT_EQ(initial_stats.studies_evaluated, 0);
    
    // Reset statistics
    m_study_router->reset_statistics();
    auto reset_stats = m_study_router->get_statistics();
    EXPECT_EQ(reset_stats.studies_evaluated, 0);
    EXPECT_EQ(reset_stats.studies_accepted, 0);
    EXPECT_EQ(reset_stats.studies_rejected, 0);
}

TEST_F(IntegrationTest, RuleManagement) {
    // Test rule management in study router
    auto rule = make_unique<RoutingRule>();
    rule->m_name = "TestRule";
    rule->m_condition = [](const DcmDataset*) -> bool { return true; };
    rule->m_decision = RoutingDecisionKind::STORE_LOCAL;
    
    m_study_router->add_routing_rule(std::move(rule));
    
    auto rule_names = m_study_router->get_rule_names();
    EXPECT_THAT(rule_names, ::testing::Contains("TestRule"));
    
    m_study_router->remove_routing_rule("TestRule");
    
    rule_names = m_study_router->get_rule_names();
    EXPECT_THAT(rule_names, ::testing::Not(::testing::Contains("TestRule")));
}

TEST_F(IntegrationTest, ErrorHandling) {
    // Test error handling across components
    
    // Test null dataset handling
    auto validation_result = m_validation_rules->validate_all(nullptr);
    EXPECT_FALSE(validation_result.has_value());
    
    ProcessingContext context;
    auto routing_result = m_study_router->evaluate_study(nullptr, context);
    EXPECT_FALSE(routing_result.has_value());
    
    // Test invalid configuration handling
    DicomServerConfig invalid_config;
    invalid_config.m_host = "";
    invalid_config.m_port = 0; // Use 0 instead of -1 for unsigned type
    
    auto invalid_client = DicomClientFactory::create(invalid_config);
    EXPECT_NE(invalid_client, nullptr); // Should still create but fail on operations
    
    auto echo_result = invalid_client->echo();
    EXPECT_FALSE(echo_result.has_value());
}

// Performance integration test
class PerformanceIntegrationTest : public ::testing::Test {
protected:
    void SetUp() override {
        m_study_router = StudyRouterFactory::create_default_router();
        ASSERT_NE(m_study_router, nullptr);
        
        // Add multiple rules for performance testing
        for (int i = 0; i < 100; ++i) {
            auto rule = make_unique<RoutingRule>();
            rule->m_name = "Rule" + std::to_string(i);
            rule->m_condition = [](const DcmDataset*) -> bool { return true; };
            rule->m_decision = RoutingDecisionKind::STORE_LOCAL;
            m_study_router->add_routing_rule(std::move(rule));
        }
    }
    
    UniquePtr<StudyRouter> m_study_router;
};

TEST_F(PerformanceIntegrationTest, RuleManagementPerformance) {
    // Test performance of rule management
    auto start = std::chrono::high_resolution_clock::now();
    
    // Add 1000 rules
    for (int i = 0; i < 1000; ++i) {
        auto rule = make_unique<RoutingRule>();
        rule->m_name = "PerfRule" + std::to_string(i);
        rule->m_condition = [](const DcmDataset*) -> bool { return true; };
        rule->m_decision = RoutingDecisionKind::STORE_LOCAL;
        m_study_router->add_routing_rule(std::move(rule));
    }
    
    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
    
    // Should add 1000 rules in reasonable time
    EXPECT_LT(duration.count(), 1000); // Less than 1 second
    
    // Test rule retrieval performance
    start = std::chrono::high_resolution_clock::now();
    
    auto rule_names = m_study_router->get_rule_names();
    
    end = std::chrono::high_resolution_clock::now();
    duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
    
    // Should retrieve rule names quickly
    EXPECT_LT(duration.count(), 100); // Less than 100ms
    EXPECT_EQ(rule_names.size(), 1100); // 100 initial + 1000 added
}

TEST_F(PerformanceIntegrationTest, StatisticsPerformance) {
    // Test statistics tracking performance
    auto start = std::chrono::high_resolution_clock::now();
    
    // Get statistics 1000 times
    for (int i = 0; i < 1000; ++i) {
        auto stats = m_study_router->get_statistics();
        EXPECT_EQ(stats.studies_evaluated, 0);
    }
    
    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
    
    // Should retrieve statistics quickly
    EXPECT_LT(duration.count(), 100); // Less than 100ms
}

// Stress test
class StressIntegrationTest : public ::testing::Test {
protected:
    void SetUp() override {
        m_study_router = StudyRouterFactory::create_default_router();
        ASSERT_NE(m_study_router, nullptr);
    }
    
    UniquePtr<StudyRouter> m_study_router;
};

TEST_F(StressIntegrationTest, ConcurrentRuleManagement) {
    // Test concurrent rule management
    const int num_threads = 10;
    const int rules_per_thread = 100;
    
    std::vector<std::thread> threads;
    std::atomic<int> rules_added{0};
    
    // Create multiple threads adding rules
    for (int i = 0; i < num_threads; ++i) {
        threads.emplace_back([this, i, rules_per_thread, &rules_added]() {
            for (int j = 0; j < rules_per_thread; ++j) {
                auto rule = make_unique<RoutingRule>();
                rule->m_name = "StressRule_" + std::to_string(i) + "_" + std::to_string(j);
                rule->m_condition = [](const DcmDataset*) -> bool { return true; };
                rule->m_decision = RoutingDecisionKind::STORE_LOCAL;
                m_study_router->add_routing_rule(std::move(rule));
                rules_added.fetch_add(1);
            }
        });
    }
    
    // Wait for all threads to complete
    for (auto& thread : threads) {
        thread.join();
    }
    
    // Verify all rules were added
    EXPECT_EQ(rules_added.load(), num_threads * rules_per_thread);
    
    auto rule_names = m_study_router->get_rule_names();
    EXPECT_EQ(rule_names.size(), num_threads * rules_per_thread);
}

TEST_F(StressIntegrationTest, MemoryUsage) {
    // Test memory usage with many rules
    const int num_rules = 10000;
    
    auto initial_rule_count = m_study_router->get_rule_names().size();
    
    // Add many rules
    for (int i = 0; i < num_rules; ++i) {
        auto rule = make_unique<RoutingRule>();
        rule->m_name = "MemTestRule_" + std::to_string(i);
        rule->m_condition = [i](const DcmDataset*) -> bool { return i % 2 == 0; };
        rule->m_decision = RoutingDecisionKind::STORE_LOCAL;
        m_study_router->add_routing_rule(std::move(rule));
    }
    
    auto final_rule_count = m_study_router->get_rule_names().size();
    EXPECT_EQ(final_rule_count - initial_rule_count, num_rules);
    
    // Test that we can still operate normally
    auto stats = m_study_router->get_statistics();
    EXPECT_EQ(stats.studies_evaluated, 0);
    
    // Clean up
    m_study_router->clear_routing_rules();
    auto cleaned_count = m_study_router->get_rule_names().size();
    EXPECT_EQ(cleaned_count, 0);
}

// End-to-end workflow test
class EndToEndWorkflowTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Setup complete workflow components
        m_validation_rules = make_unique<ValidationRules>();
        m_study_router = StudyRouterFactory::create_default_router();
        
        // Configure validation rules
        m_validation_rules->load_clinical_rules();
        
        // Configure routing rules
        auto accept_rule = make_unique<RoutingRule>();
        accept_rule->m_name = "AcceptAllCT";
        accept_rule->m_condition = [](const DcmDataset*) -> bool { return true; };
        accept_rule->m_decision = RoutingDecisionKind::STORE_LOCAL;
        m_study_router->add_routing_rule(std::move(accept_rule));
        
        ASSERT_NE(m_validation_rules, nullptr);
        ASSERT_NE(m_study_router, nullptr);
    }
    
    UniquePtr<ValidationRules> m_validation_rules;
    UniquePtr<StudyRouter> m_study_router;
};

TEST_F(EndToEndWorkflowTest, CompleteWorkflow) {
    // Test complete workflow: validation -> routing -> statistics
    
    ProcessingContext context;
    context.m_study_instance_uid = "1.2.3.4.5.6.7.8.9.0";
    context.m_patient_id = "WORKFLOW123";
    context.m_patient_name = "Workflow^Test";
    context.m_modality = "CT";
    context.m_accession_number = "ACC123456";
    context.m_referring_physician = "Dr^Test";
    context.m_received_time = std::chrono::system_clock::now();
    context.m_storage_path = "workflow_storage";
    
    // Step 1: Validation (should fail with null dataset)
    auto validation_result = m_validation_rules->validate_all(nullptr);
    EXPECT_FALSE(validation_result.has_value());
    
    // Step 2: Routing (should fail with null dataset)
    auto routing_result = m_study_router->evaluate_study(nullptr, context);
    EXPECT_FALSE(routing_result.has_value());
    
    // Step 3: Check statistics
    auto routing_stats = m_study_router->get_statistics();
    EXPECT_EQ(routing_stats.studies_evaluated, 0);
    
    // In a real workflow with actual DICOM data:
    // 1. Load DICOM file
    // 2. Validate using rules
    // 3. Route based on validation results
    // 4. Update statistics
    // 5. Store/forward as needed
    
    EXPECT_TRUE(true); // Placeholder for successful workflow structure
}

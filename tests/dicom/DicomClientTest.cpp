#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "../../src/dicom/DicomClient.h"
#include "../../src/dicom/DicomToolkitAdapter.h"
#include "../../src/common/Types.h"

using namespace dicom_gateway;
using ::testing::_;
using ::testing::Return;
using ::testing::Invoke;
using ::testing::SaveArg;

// Mock DICOM toolkit adapter for testing
class MockDicomToolkitAdapter : public IDicomToolkitAdapter {
public:
    MOCK_METHOD(Result<std::unique_ptr<DcmDataset>>, load_dataset, (const std::string& filepath), (override));
    MOCK_METHOD(Result<std::string>, get_string_value, (const DcmDataset* dataset, const std::string& tag), (override));
    MOCK_METHOD(Result<void>, set_string_value, (DcmDataset* dataset, const std::string& tag, const std::string& value), (override));
    MOCK_METHOD(Result<ByteArray>, get_pixel_data, (const DcmDataset* dataset), (override));
    MOCK_METHOD(Result<void>, save_dataset, (const DcmDataset* dataset, const std::string& filepath), (override));
    
    MOCK_METHOD(Result<bool>, establish_association, (const DicomServerConfig& config), (override));
    MOCK_METHOD(Result<void>, release_association, (), (override));
    MOCK_METHOD(Result<bool>, send_c_store, (const DcmDataset* dataset), (override));
    MOCK_METHOD(Result<std::vector<DcmDataset*>>, send_c_find, (const DcmDataset* query), (override));
    MOCK_METHOD(Result<bool>, send_c_move, (const std::string& study_uid, const std::string& destination), (override));
    MOCK_METHOD(Result<bool>, send_c_echo, (), (override));
    
    MOCK_METHOD(Result<bool>, validate_dataset, (const DcmDataset* dataset), (override));
    MOCK_METHOD(Result<std::string>, get_sop_class_uid, (const DcmDataset* dataset), (override));
    MOCK_METHOD(Result<std::string>, get_study_instance_uid, (const DcmDataset* dataset), (override));
    MOCK_METHOD(Result<std::string>, get_series_instance_uid, (const DcmDataset* dataset), (override));
    MOCK_METHOD(Result<std::string>, get_sop_instance_uid, (const DcmDataset* dataset), (override));
};

class DicomClientTest : public ::testing::Test {
protected:
    void SetUp() override {
        mock_adapter_ = std::make_unique<MockDicomToolkitAdapter>();
        client_ = std::make_unique<DicomClient>(std::move(mock_adapter_));
        
        // Setup default configuration
        config_.host = "localhost";
        config_.port = 11112;
        config_.calling_aet = "CLIENT";
        config_.called_aet = "SERVER";
        config_.timeout = std::chrono::seconds(30);
        
        client_->configure(config_);
    }
    
    void TearDown() override {
        client_.reset();
    }
    
    std::unique_ptr<MockDicomToolkitAdapter> mock_adapter_;
    std::unique_ptr<DicomClient> client_;
    DicomServerConfig config_;
};

TEST_F(DicomClientTest, ConnectSuccess) {
    EXPECT_CALL(*mock_adapter_, establish_association(_))
        .WillOnce(Return(Result<bool>::success(true)));
    
    auto result = client_->connect();
    EXPECT_TRUE(result.is_success());
    EXPECT_TRUE(result.value());
    EXPECT_TRUE(client_->is_connected());
}

TEST_F(DicomClientTest, ConnectFailure) {
    EXPECT_CALL(*mock_adapter_, establish_association(_))
        .WillOnce(Return(Result<bool>::error("Connection failed")));
    
    auto result = client_->connect();
    EXPECT_TRUE(result.is_error());
    EXPECT_FALSE(client_->is_connected());
}

TEST_F(DicomClientTest, DisconnectSuccess) {
    // First connect
    EXPECT_CALL(*mock_adapter_, establish_association(_))
        .WillOnce(Return(Result<bool>::success(true)));
    EXPECT_CALL(*mock_adapter_, release_association())
        .WillOnce(Return(Result<void>::success()));
    
    client_->connect();
    EXPECT_TRUE(client_->is_connected());
    
    auto result = client_->disconnect();
    EXPECT_TRUE(result.is_success());
    EXPECT_FALSE(client_->is_connected());
}

TEST_F(DicomClientTest, StoreDatasetSuccess) {
    // Setup connection
    EXPECT_CALL(*mock_adapter_, establish_association(_))
        .WillOnce(Return(Result<bool>::success(true)));
    
    // Mock dataset (nullptr for testing)
    DcmDataset* mock_dataset = nullptr;
    
    EXPECT_CALL(*mock_adapter_, send_c_store(mock_dataset))
        .WillOnce(Return(Result<bool>::success(true)));
    
    client_->connect();
    auto result = client_->store_dataset(mock_dataset);
    
    EXPECT_TRUE(result.is_success());
    EXPECT_TRUE(result.value());
}

TEST_F(DicomClientTest, StoreDatasetFailure) {
    // Setup connection
    EXPECT_CALL(*mock_adapter_, establish_association(_))
        .WillOnce(Return(Result<bool>::success(true)));
    
    DcmDataset* mock_dataset = nullptr;
    
    EXPECT_CALL(*mock_adapter_, send_c_store(mock_dataset))
        .WillOnce(Return(Result<bool>::error("Store failed")));
    
    client_->connect();
    auto result = client_->store_dataset(mock_dataset);
    
    EXPECT_TRUE(result.is_error());
}

TEST_F(DicomClientTest, StoreDatasetNotConnected) {
    DcmDataset* mock_dataset = nullptr;
    
    // Don't setup connection
    auto result = client_->store_dataset(mock_dataset);
    EXPECT_TRUE(result.is_error());
    EXPECT_TRUE(result.error().find("not connected") != std::string::npos);
}

TEST_F(DicomClientTest, FindStudiesSuccess) {
    // Setup connection
    EXPECT_CALL(*mock_adapter_, establish_association(_))
        .WillOnce(Return(Result<bool>::success(true)));
    
    DcmDataset* mock_query = nullptr;
    std::vector<DcmDataset*> mock_results;
    
    EXPECT_CALL(*mock_adapter_, send_c_find(mock_query))
        .WillOnce(Return(Result<std::vector<DcmDataset*>>::success(mock_results)));
    
    client_->connect();
    auto result = client_->find_studies(mock_query);
    
    EXPECT_TRUE(result.is_success());
    EXPECT_EQ(result.value().size(), 0);
}

TEST_F(DicomClientTest, MoveStudySuccess) {
    // Setup connection
    EXPECT_CALL(*mock_adapter_, establish_association(_))
        .WillOnce(Return(Result<bool>::success(true)));
    
    std::string study_uid = "1.2.3.4.5";
    std::string destination = "DESTINATION";
    
    EXPECT_CALL(*mock_adapter_, send_c_move(study_uid, destination))
        .WillOnce(Return(Result<bool>::success(true)));
    
    client_->connect();
    auto result = client_->move_study(study_uid, destination);
    
    EXPECT_TRUE(result.is_success());
    EXPECT_TRUE(result.value());
}

TEST_F(DicomClientTest, EchoSuccess) {
    // Setup connection
    EXPECT_CALL(*mock_adapter_, establish_association(_))
        .WillOnce(Return(Result<bool>::success(true)));
    
    EXPECT_CALL(*mock_adapter_, send_c_echo())
        .WillOnce(Return(Result<bool>::success(true)));
    
    client_->connect();
    auto result = client_->echo();
    
    EXPECT_TRUE(result.is_success());
    EXPECT_TRUE(result.value());
}

TEST_F(DicomClientTest, AsyncStoreSuccess) {
    // Setup connection
    EXPECT_CALL(*mock_adapter_, establish_association(_))
        .WillOnce(Return(Result<bool>::success(true)));
    
    DcmDataset* mock_dataset = nullptr;
    
    EXPECT_CALL(*mock_adapter_, send_c_store(mock_dataset))
        .WillOnce(Return(Result<bool>::success(true)));
    
    client_->connect();
    
    // Test async callback
    bool callback_called = false;
    client_->store_dataset_async(mock_dataset, [&callback_called](const Result<bool>& result) {
        EXPECT_TRUE(result.is_success());
        EXPECT_TRUE(result.value());
        callback_called = true;
    });
    
    // Wait for async operation (in real test, use condition variable)
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    EXPECT_TRUE(callback_called);
}

TEST_F(DicomClientTest, StatisticsTracking) {
    // Setup connection
    EXPECT_CALL(*mock_adapter_, establish_association(_))
        .WillOnce(Return(Result<bool>::success(true)));
    
    DcmDataset* mock_dataset = nullptr;
    
    EXPECT_CALL(*mock_adapter_, send_c_store(mock_dataset))
        .WillOnce(Return(Result<bool>::success(true)));
    
    EXPECT_CALL(*mock_adapter_, send_c_echo())
        .WillOnce(Return(Result<bool>::success(true)));
    
    client_->connect();
    
    // Perform operations
    client_->store_dataset(mock_dataset);
    client_->echo();
    
    // Check statistics
    auto stats = client_->get_statistics();
    EXPECT_EQ(stats.operations_sent, 2);
    EXPECT_EQ(stats.operations_completed, 2);
    EXPECT_EQ(stats.operations_failed, 0);
    EXPECT_GT(stats.total_operation_time.count(), 0);
    EXPECT_GT(stats.average_operation_time.count(), 0);
}

TEST_F(DicomClientTest, ResetStatistics) {
    // Setup connection and perform operation
    EXPECT_CALL(*mock_adapter_, establish_association(_))
        .WillOnce(Return(Result<bool>::success(true)));
    
    EXPECT_CALL(*mock_adapter_, send_c_echo())
        .WillOnce(Return(Result<bool>::success(true)));
    
    client_->connect();
    client_->echo();
    
    // Reset statistics
    client_->reset_statistics();
    
    auto stats = client_->get_statistics();
    EXPECT_EQ(stats.operations_sent, 0);
    EXPECT_EQ(stats.operations_completed, 0);
    EXPECT_EQ(stats.operations_failed, 0);
    EXPECT_EQ(stats.total_operation_time.count(), 0);
    EXPECT_EQ(stats.average_operation_time.count(), 0);
}

// Integration test with mock factory
TEST(DicomClientFactoryTest, CreateMockClient) {
    auto mock_client = DicomClientFactory::create_mock_client();
    EXPECT_NE(mock_client, nullptr);
    
    // Test that mock client works without real dependencies
    auto stats = mock_client->get_statistics();
    EXPECT_EQ(stats.operations_sent, 0);
}

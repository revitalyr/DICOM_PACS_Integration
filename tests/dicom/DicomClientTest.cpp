#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <fstream>
#include <filesystem>

import common;
import dicom_client;

using namespace dicom_gateway;
using ::testing::_;
using ::testing::Return;
using ::testing::Invoke;
using ::testing::SaveArg;

class DicomClientTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Setup default configuration
        m_config.m_host = "localhost";
        m_config.m_port = 9999; // Use a port that is unlikely to be open
        m_config.m_calling_aet = "GEMINI_CLIENT";
        m_config.m_called_aet = "GEMINI_SERVER";
        m_config.m_timeout = Seconds(5);

        m_client = DicomClientFactory::create(m_config);
        ASSERT_NE(m_client, nullptr);
    }
    
    void TearDown() override {
        m_client.reset();
    }
    
    IDicomClientPtr m_client;
    DicomServerConfig m_config;
};

TEST_F(DicomClientTest, EchoFailureOnNonExistentServer) {
    // This is an integration test. It should fail because no SCP is running at the configured port.
    Expected<Bool> result = m_client->echo();
    EXPECT_FALSE(result.has_value());
    if (!result) {
        // Check that the error message indicates a failure.
        EXPECT_NE(result.error().find("failed"), String::npos);
    }
}

TEST_F(DicomClientTest, StoreFailureOnNonExistentServer) {
    // Create a dummy file for the test. The content doesn't matter since the connection will fail.
    FilePath test_file = "dummy.dcm";
    std::ofstream ofs(test_file);
    ofs << "dummy";
    ofs.close();

    Expected<Bool> result = m_client->store(test_file);
    EXPECT_FALSE(result.has_value());
     if (!result) {
        EXPECT_NE(result.error().find("failed"), String::npos);
    }

    std::filesystem::remove(test_file);
}

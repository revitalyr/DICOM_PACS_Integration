module;

#include <cpr/cpr.h>
#include <nlohmann/json.hpp>

export module orthanc_connector;

import common;
import logging;

export namespace dicom_gateway {

// Orthanc connection settings
// This structure is now the single source of truth for Orthanc configuration.
export struct OrthancConfig {
    String m_host;
    UInt32 m_port;
    String m_username;
    String m_password;
    Bool m_use_https{false};
    Timeout m_timeout{Seconds{30}};
};

export struct OrthancStats {
    OperationCount m_requests_sent{0};
    OperationCount m_requests_successful{0};
    OperationCount m_requests_failed{0};

    // For atomic access, structure must be trivially copyable.
    // These default operators are suitable.
    OrthancStats() = default;
    OrthancStats(const OrthancStats&) = default;
    OrthancStats& operator=(const OrthancStats&) = default;
};

export class IOrthancConnector {
public:
    virtual ~IOrthancConnector() = default;

    // std::expected<void, E> may have compiler support issues.
    // We use std::expected<bool, E> as a reliable alternative.
    [[nodiscard]] virtual Expected<Bool> test_connection() = 0;
    
    [[nodiscard]] virtual OrthancStats get_statistics() const = 0;
};

export class OrthancConnectorFactory {
public:
    [[nodiscard]] static IOrthancConnectorPtr create(const OrthancConfig& config);
};

} // namespace dicom_gateway

// --- IMPLEMENTATION ---

namespace dicom_gateway { namespace { // Anonymous namespace for implementation details

class OrthancConnector final : public IOrthancConnector {
public:
    explicit OrthancConnector(const OrthancConfig& config);
    ~OrthancConnector() override = default;

    [[nodiscard]] Expected<Bool> test_connection() override;
    [[nodiscard]] OrthancStats get_statistics() const override;

private:
    String build_url(StringView endpoint) const;

    const OrthancConfig m_config;
    cpr::Session m_session;
    mutable Atomic<OrthancStats> m_stats{};
};

OrthancConnector::OrthancConnector(const OrthancConfig& config) : m_config(config) {
    m_session.SetHeader({{"Accept", "application/json"}});
    m_session.SetAuth(cpr::Authentication{m_config.m_username, m_config.m_password, cpr::AuthMode::BASIC});
    // cpr::Timeout expects milliseconds
    m_session.SetTimeout(cpr::Timeout{static_cast<std::int32_t>(m_config.m_timeout.count() * 1000)});
}

String OrthancConnector::build_url(StringView endpoint) const {
    const auto protocol = m_config.m_use_https ? "https://" : "http://";
    return std::format("{}{}:{}/{}", protocol, m_config.m_host, m_config.m_port, endpoint);
}

Expected<Bool> OrthancConnector::test_connection() {
    m_session.SetUrl(cpr::Url{build_url("system")});
    
    auto response = m_session.Get();
    
    auto current_stats = m_stats.load(std::memory_order_relaxed);
    current_stats.m_requests_sent++;

    if (response.status_code == 200) {
        current_stats.m_requests_successful++;
        m_stats.store(current_stats, std::memory_order_relaxed);
        LOG_INFO("Successfully connected to Orthanc.");
        return true;
    }

    current_stats.m_requests_failed++;
    m_stats.store(current_stats, std::memory_order_relaxed);
    ErrorMessage error = std::format("Failed to connect to Orthanc. Status: {}, Error: {}", response.status_code, response.error.message);
    LOG_ERROR(error);
    return std::unexpected(error);
}

OrthancStats OrthancConnector::get_statistics() const {
    return m_stats.load(std::memory_order_relaxed);
}

} } // anonymous namespace

dicom_gateway::IOrthancConnectorPtr dicom_gateway::OrthancConnectorFactory::create(const OrthancConfig& config) {
    return make_unique<OrthancConnector>(config);
}
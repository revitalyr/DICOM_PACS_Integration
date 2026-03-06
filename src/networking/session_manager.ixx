module;

#include <unordered_map>
#include <mutex>
#include <atomic>
#include <format>
#include <string>

export module session_manager;

import common;
import logging;

export namespace dicom_gateway {

export enum class SessionState {
    Idle,
    AssociationEstablished,
    ReceivingData,
    AssociationReleased,
    Aborted
};

export class Session {
public:
    Session(SessionId id, String calling_aet, String called_aet);
    ~Session() = default;

    [[nodiscard]] SessionId get_id() const;
    [[nodiscard]] String get_calling_aet() const;
    [[nodiscard]] String get_called_aet() const;

    void set_state(SessionState state);
    [[nodiscard]] SessionState get_state() const;

    void update_activity();
    [[nodiscard]] Bool is_stale(Timeout timeout) const;

    void add_dataset(DcmDatasetPtr dataset);
    // Extracts accumulated datasets, clearing internal storage (moves ownership)
    [[nodiscard]] Vector<DcmDatasetPtr> extract_datasets();

private:
    const SessionId m_id;
    const String m_calling_aet;
    const String m_called_aet;
    
    Atomic<SessionState> m_state{SessionState::Idle};
    Timestamp m_last_activity;
    mutable Mutex m_mutex;
    Vector<DcmDatasetPtr> m_datasets;
};

export class SessionManager {
public:
    [[nodiscard]] static SessionManager& instance();

    SharedPtr<Session> create_session(const String& calling_aet, const String& called_aet);
    SharedPtr<Session> get_session(const SessionId& id);
    void remove_session(const SessionId& id);
    void cleanup_stale_sessions(Timeout timeout);
    
    [[nodiscard]] Size active_sessions_count() const;

private:
    SessionManager() = default;
    ~SessionManager() = default;
    
    SessionId generate_id();

    mutable Mutex m_mutex;
    std::unordered_map<SessionId, SharedPtr<Session>> m_sessions;
    Atomic<UInt64> m_next_session_id{1};
};

// --- Implementation ---

Session::Session(SessionId id, String calling_aet, String called_aet)
    : m_id(std::move(id))
    , m_calling_aet(std::move(calling_aet))
    , m_called_aet(std::move(called_aet))
    , m_last_activity(std::chrono::system_clock::now())
{
}

SessionId Session::get_id() const { return m_id; }
String Session::get_calling_aet() const { return m_calling_aet; }
String Session::get_called_aet() const { return m_called_aet; }

void Session::set_state(SessionState state) {
    m_state.store(state, std::memory_order_relaxed);
    update_activity();
}

SessionState Session::get_state() const {
    return m_state.load(std::memory_order_relaxed);
}

void Session::update_activity() {
    LockGuard lock(m_mutex);
    m_last_activity = std::chrono::system_clock::now();
}

Bool Session::is_stale(Timeout timeout) const {
    LockGuard lock(m_mutex);
    return (std::chrono::system_clock::now() - m_last_activity) > timeout;
}

void Session::add_dataset(DcmDatasetPtr dataset) {
    LockGuard lock(m_mutex);
    m_datasets.push_back(std::move(dataset));
    update_activity();
}

Vector<DcmDatasetPtr> Session::extract_datasets() {
    LockGuard lock(m_mutex);
    Vector<DcmDatasetPtr> result = std::move(m_datasets);
    m_datasets.clear();
    return result;
}

SessionManager& SessionManager::instance() {
    static SessionManager instance;
    return instance;
}

SharedPtr<Session> SessionManager::create_session(const String& calling_aet, const String& called_aet) {
    LockGuard lock(m_mutex);
    auto id = generate_id();
    auto session = std::make_shared<Session>(id, calling_aet, called_aet);
    m_sessions[id] = session;
    LOG_INFO_FMT("Session created: {} (Calling: {}, Called: {})", id, calling_aet, called_aet);
    return session;
}

SharedPtr<Session> SessionManager::get_session(const SessionId& id) {
    LockGuard lock(m_mutex);
    auto it = m_sessions.find(id);
    if (it != m_sessions.end()) {
        return it->second;
    }
    return nullptr;
}

void SessionManager::remove_session(const SessionId& id) {
    LockGuard lock(m_mutex);
    if (m_sessions.erase(id)) {
        LOG_INFO_FMT("Session removed: {}", id);
    }
}

void SessionManager::cleanup_stale_sessions(Timeout timeout) {
    LockGuard lock(m_mutex);
    
    std::erase_if(m_sessions, [&](const auto& item) {
        const auto& [id, session] = item; // Structured binding (C++17)
        if (session->is_stale(timeout)) {
            LOG_INFO_FMT("Cleaning up stale session: {}", id);
            return true;
        }
        return false;
    });
}

Size SessionManager::active_sessions_count() const {
    LockGuard lock(m_mutex);
    return m_sessions.size();
}

SessionId SessionManager::generate_id() {
    return std::to_string(m_next_session_id.fetch_add(1, std::memory_order_relaxed));
}

} // namespace dicom_gateway
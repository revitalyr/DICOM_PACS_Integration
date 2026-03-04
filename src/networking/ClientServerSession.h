#pragma once

#include "../common/Types.h"
#include <memory>
#include <string>
#include <functional>
#include <map>
#include <thread>
#include <atomic>
#include <mutex>

namespace dicom_gateway {

// Session state
enum class SessionState {
    DISCONNECTED,
    CONNECTING,
    CONNECTED,
    AUTHENTICATED,
    PROCESSING,
    ERROR,
    DISCONNECTING
};

// Session statistics
struct SessionStatistics {
    std::string session_id;
    std::string remote_address;
    SessionState current_state = SessionState::DISCONNECTED;
    Timestamp connection_time;
    Timestamp last_activity_time;
    uint64_t bytes_sent = 0;
    uint64_t bytes_received = 0;
    uint64_t messages_sent = 0;
    uint64_t messages_received = 0;
    uint64_t errors_count = 0;
    std::chrono::milliseconds session_duration{0};
    std::string last_error;
};

// Message types for session communication
enum class MessageType {
    HANDSHAKE,
    AUTHENTICATION,
    DICOM_DATA,
    STATUS_UPDATE,
    ERROR,
    DISCONNECT,
    HEARTBEAT
};

// Session message
struct SessionMessage {
    MessageType type;
    std::string payload;
    Timestamp timestamp;
    std::map<std::string, std::string> metadata;
};

// Session event callbacks
using SessionEventCallback = std::function<void(const std::string& session_id, SessionState state)>;
using MessageCallback = std::function<void(const std::string& session_id, const SessionMessage& message)>;
using ErrorCallback = std::function<void(const std::string& session_id, const std::string& error)>;

// Client-server session manager
class ClientServerSession {
public:
    explicit ClientServerSession(const std::string& session_id);
    ~ClientServerSession();
    
    // Connection management
    Result<bool> connect(const std::string& host, uint16_t port);
    Result<void> disconnect();
    bool is_connected() const;
    SessionState get_state() const;
    
    // Authentication
    Result<bool> authenticate(const std::string& credentials);
    bool is_authenticated() const;
    
    // Message handling
    Result<bool> send_message(const SessionMessage& message);
    Result<SessionMessage> receive_message(std::chrono::milliseconds timeout = std::chrono::milliseconds(5000));
    Result<bool> send_dicom_data(const ByteArray& dicom_data, const std::map<std::string, std::string>& metadata = {});
    
    // Asynchronous operations
    void start_async_processing();
    void stop_async_processing();
    void send_message_async(const SessionMessage& message, std::function<void(const Result<bool>&)> callback);
    
    // Callback registration
    void set_state_change_callback(SessionEventCallback callback);
    void set_message_received_callback(MessageCallback callback);
    void set_error_callback(ErrorCallback callback);
    
    // Session management
    const std::string& get_session_id() const { return session_id_; }
    SessionStatistics get_statistics() const;
    void reset_statistics();
    
    // Heartbeat and health monitoring
    void start_heartbeat(std::chrono::seconds interval = std::chrono::seconds(30));
    void stop_heartbeat();
    bool is_healthy() const;
    
private:
    struct Impl;
    std::unique_ptr<Impl> pimpl_;
    
    // Internal methods
    void set_state(SessionState new_state);
    void notify_state_change(SessionState state);
    void notify_error(const std::string& error);
    void notify_message_received(const SessionMessage& message);
    void async_message_loop();
    void heartbeat_loop();
    void update_last_activity();
    
    // Member variables
    std::string session_id_;
    std::atomic<SessionState> current_state_{SessionState::DISCONNECTED};
    std::atomic<bool> async_processing_enabled_{false};
    std::atomic<bool> heartbeat_enabled_{false};
    
    // Callbacks
    SessionEventCallback state_change_callback_;
    MessageCallback message_received_callback_;
    ErrorCallback error_callback_;
    
    // Threads
    std::unique_ptr<std::thread> async_thread_;
    std::unique_ptr<std::thread> heartbeat_thread_;
    
    // Statistics
    mutable std::mutex stats_mutex_;
    SessionStatistics stats_;
    
    // Synchronization
    mutable std::mutex state_mutex_;
    mutable std::mutex callbacks_mutex_;
};

// Session manager for multiple sessions
class SessionManager {
public:
    SessionManager();
    ~SessionManager();
    
    // Session lifecycle
    std::shared_ptr<ClientServerSession> create_session(const std::string& session_id = "");
    Result<bool> remove_session(const std::string& session_id);
    std::shared_ptr<ClientServerSession> get_session(const std::string& session_id);
    std::vector<std::shared_ptr<ClientServerSession>> get_all_sessions();
    
    // Bulk operations
    void disconnect_all_sessions();
    void cleanup_inactive_sessions(std::chrono::minutes max_inactive_time = std::chrono::minutes(30));
    
    // Statistics
    struct ManagerStatistics {
        uint64_t total_sessions_created = 0;
        uint64_t total_sessions_removed = 0;
        uint64_t active_sessions = 0;
        uint64_t inactive_sessions = 0;
        std::chrono::milliseconds total_uptime{0};
    };
    
    ManagerStatistics get_statistics() const;
    void reset_statistics();
    
    // Callbacks for session events
    void set_session_created_callback(SessionEventCallback callback);
    void set_session_removed_callback(SessionEventCallback callback);
    
private:
    struct Impl;
    std::unique_ptr<Impl> pimpl_;
    
    // Internal methods
    std::string generate_session_id();
    void cleanup_session(const std::string& session_id);
    void notify_session_created(const std::string& session_id);
    void notify_session_removed(const std::string& session_id);
    
    // Session storage
    std::map<std::string, std::shared_ptr<ClientServerSession>> sessions_;
    mutable std::mutex sessions_mutex_;
    
    // Callbacks
    SessionEventCallback session_created_callback_;
    SessionEventCallback session_removed_callback_;
    
    // Statistics
    mutable std::mutex stats_mutex_;
    ManagerStatistics stats_;
    
    // Cleanup thread
    std::unique_ptr<std::thread> cleanup_thread_;
    std::atomic<bool> cleanup_enabled_{false};
};

// Factory for creating sessions
class SessionFactory {
public:
    static std::shared_ptr<ClientServerSession> create_client_session(const std::string& host, uint16_t port);
    static std::shared_ptr<ClientServerSession> create_server_session(int server_port);
    static std::shared_ptr<ClientServerSession> create_mock_session(); // For testing
};

} // namespace dicom_gateway

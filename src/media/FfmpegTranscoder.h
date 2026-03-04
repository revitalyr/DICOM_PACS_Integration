#pragma once

#include "../common/Types.h"
#include <memory>
#include <string>
#include <vector>
#include <functional>
#include <map>

namespace dicom_gateway {

// Transcoding configuration
struct TranscodeConfig {
    std::string input_format = "DICOM";
    std::string output_format = "MP4";
    std::string codec = "libx264";
    int width = 0;  // 0 = keep original
    int height = 0;  // 0 = keep original
    int bitrate = 1000000;  // 1 Mbps default
    int framerate = 30;
    std::string pixel_format = "yuv420p";
    std::map<std::string, std::string> custom_params;
};

// Transcoding progress callback
using ProgressCallback = std::function<void(int progress_percent)>;

// Transcoding result
struct TranscodeResult {
    bool success = false;
    std::string output_path;
    std::string error_message;
    std::chrono::milliseconds processing_time{0};
    size_t input_size = 0;
    size_t output_size = 0;
};

// FFmpeg-based DICOM media transcoder
class FfmpegTranscoder {
public:
    FfmpegTranscoder();
    ~FfmpegTranscoder();
    
    // Configuration
    void set_default_config(const TranscodeConfig& config);
    void set_temp_directory(const std::string& temp_dir);
    
    // Transcoding operations
    Result<TranscodeResult> transcode_dicom_to_video(const std::string& dicom_path, const std::string& output_path);
    Result<TranscodeResult> transcode_dicom_to_image_sequence(const std::string& dicom_path, const std::string& output_dir);
    Result<TranscodeResult> transcode_dicom_to_image(const std::string& dicom_path, const std::string& output_path);
    Result<TranscodeResult> transcode_with_config(const std::string& dicom_path, const std::string& output_path, const TranscodeConfig& config);
    
    // Asynchronous transcoding
    void transcode_async(const std::string& dicom_path, const std::string& output_path, 
                        std::function<void(const Result<TranscodeResult>&)> callback);
    void transcode_async_with_config(const std::string& dicom_path, const std::string& output_path,
                                   const TranscodeConfig& config,
                                   std::function<void(const Result<TranscodeResult>&)> callback);
    
    // Progress monitoring
    void set_progress_callback(ProgressCallback callback);
    bool is_transcoding() const;
    float get_current_progress() const;
    void cancel_transcoding();
    
    // Supported formats
    std::vector<std::string> get_supported_input_formats() const;
    std::vector<std::string> get_supported_output_formats() const;
    bool supports_format(const std::string& format) const;
    
    // Presets
    struct Preset {
        std::string name;
        std::string description;
        TranscodeConfig config;
    };
    
    std::vector<Preset> get_available_presets() const;
    Result<void> load_preset(const std::string& preset_name);
    Result<void> save_preset(const std::string& preset_name, const TranscodeConfig& config);
    
    // Statistics
    struct TranscodeStatistics {
        uint64_t transcodes_attempted = 0;
        uint64_t transcodes_completed = 0;
        uint64_t transcodes_failed = 0;
        uint64_t transcodes_cancelled = 0;
        std::chrono::milliseconds total_processing_time{0};
        std::chrono::milliseconds average_processing_time{0};
        size_t total_input_bytes = 0;
        size_t total_output_bytes = 0;
        std::map<std::string, uint64_t> format_usage;
        std::string last_error;
    };
    
    TranscodeStatistics get_statistics() const;
    void reset_statistics();
    
private:
    struct Impl;
    std::unique_ptr<Impl> pimpl_;
    
    // Helper methods
    Result<std::string> extract_pixel_data_to_temp_file(const std::string& dicom_path);
    Result<std::string> create_ffmpeg_command(const std::string& input_path, const std::string& output_path, const TranscodeConfig& config);
    Result<bool> execute_ffmpeg_command(const std::string& command);
    void cleanup_temp_files();
    void update_statistics(bool success, std::chrono::milliseconds duration, size_t input_size, size_t output_size);
};

// Factory for creating transcoders
class FfmpegTranscoderFactory {
public:
    static std::unique_ptr<FfmpegTranscoder> create_transcoder();
    static std::unique_ptr<FfmpegTranscoder> create_mock_transcoder(); // For testing
};

// Utility functions
namespace transcode_utils {
    Result<TranscodeConfig> create_video_config(int width = 0, int height = 0, int bitrate = 1000000);
    Result<TranscodeConfig> create_image_config(const std::string& format = "PNG", int quality = 90);
    Result<TranscodeConfig> create_lossless_config();
    Result<TranscodeConfig> create_streaming_config(int target_bitrate = 2000000);
    
    std::string get_format_extension(const std::string& format);
    bool is_video_format(const std::string& format);
    bool is_image_format(const std::string& format);
}

} // namespace dicom_gateway

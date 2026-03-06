module;

#pragma warning(push)                     // save current warning set
#pragma warning(disable : 5202 4067)
#ifdef USE_FFMPEG && USE_FFMPEG!=0
    extern "C" {
        #include <libavformat/avformat.h>
        #include <libavutil/avutil.h>
        #include <libavcodec/avcodec.h> // new include added
    }
#endif
#pragma warning(pop)                      // restore previous settings

#include <format>

export module ffmpeg_transcoder;

import common;
import logging;

export namespace dicom_gateway {

/**
 * @brief Interface for video file transcoding.
 * Abstracts low-level multimedia library operations.
 */
export class IFfmpegTranscoder {
public:
    virtual ~IFfmpegTranscoder() = default;

    /**
     * @brief Transcodes (repacks) video file from one format to another.
     * @param input_path Path to source file.
     * @param output_path Path to target file.
     * @param output_format String defining output format (e.g., "mp4").
     * @return true on success, otherwise ErrorMessage.
     */
    [[nodiscard]] virtual Expected<Bool> transcode(const FilePath& input_path, const FilePath& output_path, const String& output_format) = 0;
};

/**
 * @brief Factory for creating IFfmpegTranscoder instances.
 */
export class FfmpegTranscoderFactory {
public:
    [[nodiscard]] static SharedPtr<IFfmpegTranscoder> create();
};

// --- IMPLEMENTATION ---

#pragma warning(push)                     // save current warning set
#pragma warning(disable : 5202 4067)
#if !defined(USE_FFMPEG) || USE_FFMPEG==0
    namespace impl {
        class FfmpegTranscoderStub final : public IFfmpegTranscoder {
        public:
            FfmpegTranscoderStub() = default;
            [[nodiscard]] Expected<Bool> transcode(const FilePath&, const FilePath&, const String&) override {
                const char* error_msg = "FFmpeg support is disabled. Transcoding is not available.";
                LOG_WARNING(error_msg);
                return std::unexpected(error_msg);
            }
        };
    } // anonymous namespace

    SharedPtr<IFfmpegTranscoder> FfmpegTranscoderFactory::create() {
        return std::make_shared<impl::FfmpegTranscoderStub>();
    }

#endif
#pragma warning(pop)                      // restore previous settings

} // namespace dicom_gateway
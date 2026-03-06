module;

#include <expected>
#include <string>

export module error_handling;

import types;

export namespace dicom_errors {

// Error handling types
export using ErrorMessage = dicom_types::String;
export template<typename T>
using Expected = std::expected<T, ErrorMessage>;

// Helper functions for std::expected
export template<typename T>
constexpr Expected<T> make_success(T&& value) noexcept {
    return Expected<T>{std::forward<T>(value)};
}

export constexpr Expected<std::monostate> make_success() noexcept {
    return Expected<std::monostate>{};
}

export template<typename T>
constexpr Expected<T> make_error(dicom_types::StringView error) noexcept {
    return std::unexpected{ErrorMessage{error}};
}

} // namespace dicom_errors

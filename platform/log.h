
// ================================================================================
// +------------------------------------------------+
// | TG Bot: @imguisource_bot                       |
// | ImGui Source: @ImGui_Source_FIXNEY                        |
// | shit src 🧨: @il2cpp_src                        |
// +------------------------------------------------+
// ================================================================================

#pragma once
#if defined(ESPFULL_STEALTH)
namespace platform::detail {
template <class... Args>
inline void swallow_log(const char*, const Args&...) noexcept {}
}  // namespace platform::detail
#define ESP_TAG ""
#define LOGI(...) do { if (false) ::platform::detail::swallow_log(__VA_ARGS__); } while (0)
#define LOGW(...) do { if (false) ::platform::detail::swallow_log(__VA_ARGS__); } while (0)
#define LOGE(...) do { if (false) ::platform::detail::swallow_log(__VA_ARGS__); } while (0)
#else
#include <android/log.h>
#define ESP_TAG "espFULL"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, ESP_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, ESP_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, ESP_TAG, __VA_ARGS__)
#endif

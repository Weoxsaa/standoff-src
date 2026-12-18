
// ================================================================================
// Скачано через бота @imguisource_bot
// Каналы проекта:
// -> ImGui Source: t.me/ImGui_Source_FIXNEY
// -> shit src 🧨: t.me/il2cpp_src
// ================================================================================

// System clipboard through JNI (ClipboardManager of the host app). Best effort: failures just return false / "".
#pragma once
#include <jni.h>

#include <string>

namespace platform {

void clipboard_init(JNIEnv* env);                 // remembers the JavaVM (call once from any Java-attached thread)
bool clipboard_set(const std::string& text);
std::string clipboard_get();

}  // namespace platform

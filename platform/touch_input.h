
// ================================================================================
// Verified source from @imguisource_bot
// Main chat/ch: @ImGui_Source_FIXNEY (ImGui Source)
// Reserve: @il2cpp_src (shit src 🧨)
// ================================================================================

// Touch input for the overlay. Unity delivers every touch to UnityPlayer.nativeInjectEvent(InputEvent, int) (a registered JNI native in
// libunity.so, RVA 0x5B9FB6C in this build, measured: not patched by Nuar). Our hook there reads the MotionEvent over JNI, decides whether the
// touch belongs to the menu (it started inside one of the rectangles the menu published last frame) and either queues it for ImGui and swallows
// it, or lets the game have it untouched.
#pragma once
#include <jni.h>

#include <cstdint>
#include <mutex>
#include <vector>

namespace platform {

struct TouchEvent { enum Kind : uint8_t { Down, Move, Up } kind; float x, y; };
struct Rect { float x0, y0, x1, y1; };

class TouchInput {
public:
    // Hook body: true = event consumed (menu), false = pass to the game.
    bool on_event(JNIEnv* env, jobject ev);
    // Render thread: rectangles (display pixels) in which a new touch belongs to the menu. Replaced every frame.
    void set_capture_rects(const Rect* r, int n);
    // Render thread: events since the last call, in order.
    std::vector<TouchEvent> drain();
    uint32_t seen() const { return seen_; }
    uint32_t swallowed() const { return swallowed_; }
    float last_x() const { return last_x_; }
    float last_y() const { return last_y_; }

private:
    bool init_jni(JNIEnv* env);
    std::mutex mu_;
    std::vector<Rect> rects_;
    std::vector<TouchEvent> q_;
    bool jni_ready_ = false, jni_failed_ = false, captured_ = false;
    int tracked_id_ = -1;
    jclass cls_ = nullptr;
    jmethodID m_action_ = nullptr, m_index_ = nullptr, m_count_ = nullptr, m_pid_ = nullptr, m_x_ = nullptr, m_y_ = nullptr;
    uint32_t seen_ = 0, swallowed_ = 0;
    float last_x_ = 0, last_y_ = 0;
};

}  // namespace platform

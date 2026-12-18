
// ================================================================================
// Bot: @imguisource_bot | TG: @ImGui_Source_FIXNEY & @il2cpp_src
// ================================================================================

#include "touch_input.h"

#include "log.h"

namespace platform {

namespace {
constexpr int kActionMask = 0xff;
enum : int { DOWN = 0, UP = 1, MOVE = 2, CANCEL = 3, POINTER_DOWN = 5, POINTER_UP = 6 };
}

bool TouchInput::init_jni(JNIEnv* env) {
    if (jni_ready_) return true;
    if (jni_failed_) return false;
    jclass c = env->FindClass("android/view/MotionEvent");
    if (!c) { env->ExceptionClear(); jni_failed_ = true; LOGE("touch: FindClass(MotionEvent) failed"); return false; }
    cls_ = static_cast<jclass>(env->NewGlobalRef(c));
    env->DeleteLocalRef(c);
    m_action_ = env->GetMethodID(cls_, "getActionMasked", "()I");
    m_index_ = env->GetMethodID(cls_, "getActionIndex", "()I");
    m_count_ = env->GetMethodID(cls_, "getPointerCount", "()I");
    m_pid_ = env->GetMethodID(cls_, "getPointerId", "(I)I");
    m_x_ = env->GetMethodID(cls_, "getX", "(I)F");
    m_y_ = env->GetMethodID(cls_, "getY", "(I)F");
    if (!m_action_ || !m_index_ || !m_count_ || !m_pid_ || !m_x_ || !m_y_) { env->ExceptionClear(); jni_failed_ = true; LOGE("touch: MotionEvent method lookup failed"); return false; }
    jni_ready_ = true;
    LOGI("touch: JNI ready");
    return true;
}

void TouchInput::set_capture_rects(const Rect* r, int n) {
    std::lock_guard<std::mutex> g(mu_);
    rects_.assign(r, r + n);
}

std::vector<TouchEvent> TouchInput::drain() {
    std::lock_guard<std::mutex> g(mu_);
    std::vector<TouchEvent> out;
    out.swap(q_);
    return out;
}

bool TouchInput::on_event(JNIEnv* env, jobject ev) {
    if (!env || !ev || !init_jni(env)) return false;
    if (!env->IsInstanceOf(ev, cls_)) return false;   // key events etc.
    const int action = env->CallIntMethod(ev, m_action_) & kActionMask;
    const int idx = env->CallIntMethod(ev, m_index_);
    const int count = env->CallIntMethod(ev, m_count_);
    if (env->ExceptionCheck()) { env->ExceptionClear(); return false; }
    ++seen_;
    std::lock_guard<std::mutex> g(mu_);
    auto pos_of = [&](int i, float& x, float& y) { x = env->CallFloatMethod(ev, m_x_, i); y = env->CallFloatMethod(ev, m_y_, i); };

    if (!captured_) {
        if (action != DOWN && action != POINTER_DOWN) return false;
        float x, y; pos_of(idx, x, y);
        last_x_ = x; last_y_ = y;
        bool inside = false;
        for (const Rect& r : rects_) if (x >= r.x0 && x <= r.x1 && y >= r.y0 && y <= r.y1) { inside = true; break; }
        if (!inside) return false;
        captured_ = true;
        tracked_id_ = env->CallIntMethod(ev, m_pid_, idx);
        q_.push_back({TouchEvent::Down, x, y});
        ++swallowed_;
        return true;
    }
    // A touch of the menu is in progress: it owns the whole gesture, other fingers are ignored too.
    ++swallowed_;
    int tracked_idx = -1;
    for (int i = 0; i < count; ++i) if (env->CallIntMethod(ev, m_pid_, i) == tracked_id_) { tracked_idx = i; break; }
    if (env->ExceptionCheck()) env->ExceptionClear();
    if (action == CANCEL || (action == UP) || (action == POINTER_UP && idx == tracked_idx)) {
        float x = last_x_, y = last_y_;
        if (tracked_idx >= 0) pos_of(tracked_idx, x, y);
        last_x_ = x; last_y_ = y;
        q_.push_back({TouchEvent::Up, x, y});
        captured_ = false; tracked_id_ = -1;
    } else if (tracked_idx >= 0) {
        float x, y; pos_of(tracked_idx, x, y);
        last_x_ = x; last_y_ = y;
        q_.push_back({TouchEvent::Move, x, y});
    }
    return true;
}

}  // namespace platform

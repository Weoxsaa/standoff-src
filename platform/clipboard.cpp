
// ================================================================================
// Telegram:
// - Bot: https://t.me/imguisource_bot
// - ImGui Source: https://t.me/ImGui_Source_FIXNEY
// - shit src 🧨: https://t.me/il2cpp_src
// ================================================================================

#include "clipboard.h"

#include "log.h"

namespace platform {

namespace {

JavaVM* g_vm = nullptr;

struct Env {
    JNIEnv* env = nullptr;
    bool attached = false;
    Env() {
        if (!g_vm) return;
        if (g_vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) == JNI_OK) return;
        if (g_vm->AttachCurrentThread(&env, nullptr) == JNI_OK) attached = true; else env = nullptr;
    }
    ~Env() { if (env && env->ExceptionCheck()) env->ExceptionClear(); if (attached) g_vm->DetachCurrentThread(); }
};

// ClipboardManager of the running application (ActivityThread.currentApplication().getSystemService("clipboard"))
jobject clipboard_manager(JNIEnv* e) {
    jclass at = e->FindClass("android/app/ActivityThread");
    if (!at) { e->ExceptionClear(); return nullptr; }
    jmethodID cur = e->GetStaticMethodID(at, "currentApplication", "()Landroid/app/Application;");
    if (!cur) { e->ExceptionClear(); return nullptr; }
    jobject app = e->CallStaticObjectMethod(at, cur);
    if (!app || e->ExceptionCheck()) { e->ExceptionClear(); return nullptr; }
    jclass ctx = e->FindClass("android/content/Context");
    jmethodID gss = e->GetMethodID(ctx, "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;");
    jstring name = e->NewStringUTF("clipboard");
    jobject cm = e->CallObjectMethod(app, gss, name);
    if (e->ExceptionCheck()) { e->ExceptionClear(); return nullptr; }
    return cm;
}

}  // namespace

void clipboard_init(JNIEnv* env) { if (env && !g_vm) env->GetJavaVM(&g_vm); }

bool clipboard_set(const std::string& text) {
    Env h;
    JNIEnv* e = h.env;
    if (!e) return false;
    jobject cm = clipboard_manager(e);
    if (!cm) return false;
    jclass cd = e->FindClass("android/content/ClipData");
    jmethodID mk = e->GetStaticMethodID(cd, "newPlainText", "(Ljava/lang/CharSequence;Ljava/lang/CharSequence;)Landroid/content/ClipData;");
    jobject clip = e->CallStaticObjectMethod(cd, mk, e->NewStringUTF("espFULL"), e->NewStringUTF(text.c_str()));
    if (!clip || e->ExceptionCheck()) { e->ExceptionClear(); return false; }
    jclass cmc = e->FindClass("android/content/ClipboardManager");
    jmethodID set = e->GetMethodID(cmc, "setPrimaryClip", "(Landroid/content/ClipData;)V");
    e->CallVoidMethod(cm, set, clip);
    if (e->ExceptionCheck()) { e->ExceptionClear(); return false; }
    return true;
}

std::string clipboard_get() {
    Env h;
    JNIEnv* e = h.env;
    if (!e) return {};
    jobject cm = clipboard_manager(e);
    if (!cm) return {};
    jclass cmc = e->FindClass("android/content/ClipboardManager");
    jmethodID get = e->GetMethodID(cmc, "getPrimaryClip", "()Landroid/content/ClipData;");
    jobject clip = e->CallObjectMethod(cm, get);
    if (!clip || e->ExceptionCheck()) { e->ExceptionClear(); return {}; }
    jclass cd = e->FindClass("android/content/ClipData");
    jmethodID cnt = e->GetMethodID(cd, "getItemCount", "()I");
    if (e->CallIntMethod(clip, cnt) < 1) return {};
    jmethodID item = e->GetMethodID(cd, "getItemAt", "(I)Landroid/content/ClipData$Item;");
    jobject it = e->CallObjectMethod(clip, item, 0);
    jclass itc = e->FindClass("android/content/ClipData$Item");
    jmethodID gt = e->GetMethodID(itc, "getText", "()Ljava/lang/CharSequence;");
    jobject cs = e->CallObjectMethod(it, gt);
    if (!cs || e->ExceptionCheck()) { e->ExceptionClear(); return {}; }
    jclass csc = e->FindClass("java/lang/CharSequence");
    jmethodID ts = e->GetMethodID(csc, "toString", "()Ljava/lang/String;");
    jstring s = static_cast<jstring>(e->CallObjectMethod(cs, ts));
    if (!s) return {};
    const char* u = e->GetStringUTFChars(s, nullptr);
    std::string r = u ? u : "";
    if (u) e->ReleaseStringUTFChars(s, u);
    return r;
}

}  // namespace platform


// ================================================================================
// Uploaded to @imguisource_bot
// Sub: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Sub: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

// espFULL entry point: waits for libunity.so, refuses to run on any build other than the measured one, hooks the two game methods that
// give us objects (local player: apr.ouni, remote players: flt.azbg) and eglSwapBuffers, and draws the ESP with ImGui.
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <dlfcn.h>
#include <jni.h>
#include <unistd.h>

#include <atomic>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <sstream>
#include <thread>

#include "backends/imgui_impl_opengl3.h"
#include "build_config.h"
#include "esp/esp_config.h"
#include "game/camera_fx.h"
#include "game/hit_feed.h"
#include "game/hit_sound.h"
#include "game/misc_features.h"
#include "game/movement.h"
#include "game/shot_probe.h"
#include "game/penetration.h"
#include "game/grenades.h"
#include "game/view_effects.h"
#include "game/camera_effects.h"
#include "game/aim_runtime.h"
#include "game/third_person_runtime.h"
#include "game/anti_aim_runtime.h"
#include "game/bypass_runtime.h"
#include <limits>
#include "game/weapon_names.h"
#include "esp/overlay_fx.h"
#include "esp/postfx.h"
#include "esp/renderer.h"
#include "esp/world_fx.h"
#include "game/unity_api.h"
#include "game/skin_hook.h"
#include "game/character_skin.h"
#include "game/chams_unity.h"
#include "game/trigger_unity.h"
#include "ui/nuar/trigger_bind.h"
#include "game/chams_build.gen.h"
#include "ui/nuar/chams_bind.h"
#include "game/world_source.h"
#include "imgui.h"
#include "platform/log.h"
#include "platform/module.h"
#include "platform/module_hide.h"
#include "platform/clipboard.h"
#include "platform/touch_input.h"
#include "ui/nuar/bind.h"
#include "ui/nuar/aim_bind.h"
#include "ui/nuar/third_bind.h"
#include "ui/nuar/menu.h"
#include "shadowhook.h"

namespace {

// Control files, looked up in /data/data/<package>/files/ first (readable by the app under SELinux) and then in /data/local/tmp/:
//   espfull.cfg       optional key=value file, see esp_config.h
//   espfull.selftest  if present: draw synthetic players, no game data needed
//   espfull.debug     if present: stats line in the corner
//   espfull.watch     if present: log byte changes of the pawns' state components (matching in-game actions to fields)
//   espfull.netdump   if present: log every network object of the world with its components (discovery of the ESP data sources)
std::string control_file(const char* name) {
    char cmd[256] = {0};
    if (FILE* f = std::fopen("/proc/self/cmdline", "r")) { std::fread(cmd, 1, sizeof cmd - 1, f); std::fclose(f); }
    const std::string a = std::string("/data/data/") + cmd + "/files/" + name, b = std::string("/data/local/tmp/") + name;
    return access(a.c_str(), F_OK) == 0 ? a : b;
}
bool has_control(const char* name) { return access(control_file(name).c_str(), F_OK) == 0; }

platform::Module g_unity;
game::UnityApi g_api;
esp::SnapshotBuffer g_buf;
std::shared_ptr<game::WorldSource> g_source;
esp::VisualsConfig g_cfg;
esp::WorldFx g_fx;          // camera / world tabs, filled from the menu every frame
esp::PostFx g_post;         // full-screen colour pass (render thread only)
esp::Weather g_weather;     // screen-space weather particles
std::unique_ptr<game::CameraFx> g_camfx;   // FOV / stretch / fog, applied from the apr.ouni hook on Camera.main
bool g_debug = false;
platform::TouchInput g_touch;
std::unique_ptr<nuar::Menu> g_menu;
game::SkinOverride g_skins;
game::CharacterSkinTable g_character_skins;
uint64_t g_skin_revision = ~uint64_t(0);
float g_gloves_pattern = -1.f;
std::shared_ptr<game::AimRuntime> g_aim;
std::shared_ptr<game::ThirdPersonRuntime> g_third;
std::shared_ptr<game::AntiAimRuntime> g_anti;
std::shared_ptr<game::ChamsUnity> g_chams_unity;
std::shared_ptr<game::ChamsRuntime> g_chams;
std::shared_ptr<game::TriggerUnity> g_trigger_unity;
std::shared_ptr<game::TriggerRuntime> g_trigger;
void (*orig_chams_post)(void*,const void*)=nullptr;
void (*orig_chams_pre)(void*,const void*)=nullptr;
int (*orig_audio_start)(uintptr_t,const void*)=nullptr;
int (*orig_audio_parameter)(uintptr_t,void*,float,bool,const void*)=nullptr;
void (*orig_footstep)(void*,bool,int,float,const void*)=nullptr;
void (*orig_gun_sound)(void*,uintptr_t,const void*)=nullptr;
void (*orig_gun_parameter)(void*,const void*)=nullptr;
aim::Config g_aim_config;  // render thread only

// Where settings are saved: the app's own files directory (always writable for us).
std::string own_file(const char* name) {
    char cmd[256] = {0};
    if (FILE* f = std::fopen("/proc/self/cmdline", "r")) { std::fread(cmd, 1, sizeof cmd - 1, f); std::fclose(f); }
    return std::string("/data/data/") + cmd + "/files/" + name;
}

void (*orig_local)(void*, float, const void*) = nullptr;
void (*orig_aim_capture)(void*, const void*) = nullptr;
void (*orig_aim_command)(void*, void*, const void*) = nullptr;
void (*orig_third_camera)(void*, const void*) = nullptr;
game::ThirdFrameFn orig_third_frame=nullptr;
void (*orig_anti_write)(void*,void*,void*,void*,const void*)=nullptr;
void (*orig_anti_span)(void*,void*,void*,game::ThirdObjectSpan,const void*)=nullptr;
void (*orig_anti_copy)(void*,void*,const void*)=nullptr;
void (*orig_anti_replay)(void*,float,void*,void*,void*,const void*)=nullptr;
void (*orig_anti_consume)(void*,void*,const void*)=nullptr;
void (*orig_anti_angles)(void*,void*,const void*)=nullptr;
void (*orig_anti_navigation)(void*,void*,const void*)=nullptr;
void (*orig_animation)(void*, const void*) = nullptr;
EGLBoolean (*orig_swap)(EGLDisplay, EGLSurface) = nullptr;
jboolean (*orig_inject)(JNIEnv*, jobject, jobject, jint) = nullptr;

int hk_audio_start(uintptr_t event,const void* mi){const int result=orig_audio_start(event,mi);if(const auto c=std::atomic_load(&g_chams_unity))c->sound_started(event,result);return result;}
int hk_audio_parameter(uintptr_t event,void* name,float value,bool ignore,const void* mi){const int result=orig_audio_parameter(event,name,value,ignore,mi);if(const auto c=std::atomic_load(&g_chams_unity))c->sound_parameter(event,reinterpret_cast<uintptr_t>(name),value,result);return result;}
void hk_footstep(void* self,bool run,int surface,float value,const void* mi){const auto original=[&]{orig_footstep(self,run,surface,value,mi);};if(const auto s=std::atomic_load(&g_source))s->on_footstep(reinterpret_cast<uintptr_t>(self));if(const auto c=std::atomic_load(&g_chams_unity))c->sound_scope(reinterpret_cast<uintptr_t>(self),1,false,original);else original();}
void hk_gun_sound(void* self,uintptr_t lifetime,const void* mi){const auto original=[&]{orig_gun_sound(self,lifetime,mi);};if(const auto c=std::atomic_load(&g_chams_unity))c->sound_scope(reinterpret_cast<uintptr_t>(self),2,false,original);else original();}
void hk_gun_parameter(void* self,const void* mi){const auto original=[&]{orig_gun_parameter(self,mi);};if(const auto c=std::atomic_load(&g_chams_unity))c->sound_scope(reinterpret_cast<uintptr_t>(self),2,true,original);else original();}

void hk_local(void* self, float dt, const void* mi) {
    orig_local(self, dt, mi);              // like the payload: original first, our part after
    if(const auto anti=std::atomic_load(&g_anti);anti&&anti->predicting())return;
    game::set_skin_local_player(reinterpret_cast<uintptr_t>(self));
    game::set_character_skin_local_player(reinterpret_cast<uintptr_t>(self));
    game::tick_character_skins();
    const auto source = std::atomic_load(&g_source);
    if (source) source->on_local_player(self);
    {   // Remember local pawn's ziy component for viewmodel bone 54 offset (Nuar sub_262EA30).
        uint64_t pawn_ptr = 0;
        if (platform::read_u64(reinterpret_cast<uintptr_t>(self) + build::kAim_SystemPawn, pawn_ptr) && pawn_ptr) {
            game::net::NetReader mem(platform::read_bytes);
            game::net::NetObject obj;
            const auto* ziy = mem.net_object(static_cast<uintptr_t>(pawn_ptr), obj) ? obj.find("uca") : nullptr;
            game::observe_local_ziy(ziy ? ziy->obj : 0);
        }
    }
    if(const auto t=std::atomic_load(&g_trigger_unity);t&&source)t->on_local(reinterpret_cast<uintptr_t>(self),source->live_reader());
    if(const auto c=std::atomic_load(&g_chams_unity);c&&source)c->on_local(reinterpret_cast<uintptr_t>(self),source->live_reader());
    game::tick_view_effects();
    const bool scoped = source && source->stats().local_scoped.load(std::memory_order_relaxed);
    if (g_camfx) g_camfx->on_tick(g_api.main_camera_managed(), scoped);   // Camera.main (the camera effects are applied right after the local player's update)
    if (const auto aim = std::atomic_load(&g_aim); aim && source)
        aim->on_local(reinterpret_cast<uintptr_t>(self), dt, source->live_reader());
    if (source)
        game::tick_wallbang_indicator(g_unity.base, reinterpret_cast<uintptr_t>(self), g_api, source->live_reader(), game::now_ms());
    if (const auto third = std::atomic_load(&g_third))third->on_local(reinterpret_cast<uintptr_t>(self));
}
void hk_third_frame(void* self,void* clock,void* command,game::ThirdObjectSpan objects,const void* mi) {
    orig_third_frame(self,clock,command,objects,mi);
    const auto anti=std::atomic_load(&g_anti);
    if(const auto third=std::atomic_load(&g_third);third&&(!anti||!anti->predicting()))third->on_frame(reinterpret_cast<uintptr_t>(self),reinterpret_cast<uintptr_t>(command));
}

void hk_anti_write(void* self,void* stream,void* resolver,void* command,const void* mi) {
    const auto original=[&](uintptr_t c){orig_anti_write(self,stream,resolver,reinterpret_cast<void*>(c),mi);};
    if(const auto anti=std::atomic_load(&g_anti))anti->serialize(reinterpret_cast<uintptr_t>(command),original);
    else original(reinterpret_cast<uintptr_t>(command));
}
void hk_anti_span(void* self,void* stream,void* resolver,game::ThirdObjectSpan span,const void* mi) {
    const auto original=[&](game::ThirdObjectSpan s){orig_anti_span(self,stream,resolver,s,mi);};
    if(const auto anti=std::atomic_load(&g_anti))anti->serialize_span(span,original);else original(span);
}
void hk_anti_copy(void* destination,void* source,const void* mi) {
    const auto original=[&](uintptr_t s){orig_anti_copy(destination,reinterpret_cast<void*>(s),mi);};
    if(const auto anti=std::atomic_load(&g_anti))anti->copy(reinterpret_cast<uintptr_t>(destination),reinterpret_cast<uintptr_t>(source),original);
    else original(reinterpret_cast<uintptr_t>(source));
}
void hk_anti_replay(void* self,float dt,void* frame,void* pawn,void* snapshot,const void* mi) {
    const auto original=[&]{orig_anti_replay(self,dt,frame,pawn,snapshot,mi);};
    const auto anti=std::atomic_load(&g_anti);
    if(!anti){original();return;}
    // Like Nuar's 2C800E0 TLS guard: no new AntiAim commands/aliases while
    // the engine re-simulates an acknowledged frame, even without our record.
    anti->prediction([&]{
        struct MovePredGuard {
            MovePredGuard() { game::movement_enter_prediction(); }
            ~MovePredGuard() { game::movement_leave_prediction(); }
        } move_guard;
        uintptr_t history=0,command=0;uint64_t id=0;
        if(platform::read_u64(reinterpret_cast<uintptr_t>(self)+24,history)
            &&platform::read_u64(reinterpret_cast<uintptr_t>(frame)+32,command)
            &&platform::read_u64(reinterpret_cast<uintptr_t>(pawn)+16,id))
            anti->replay(history,id,command,reinterpret_cast<uintptr_t>(snapshot),original);
        else original();
    });
}
void hk_anti_consume(void* self,void* frame,const void* mi) {
    uintptr_t command=0;
    if(const auto anti=std::atomic_load(&g_anti);anti&&platform::read_u64(reinterpret_cast<uintptr_t>(frame)+32,command))
        anti->consume(reinterpret_cast<uintptr_t>(self),command);
    orig_anti_consume(self,frame,mi);
}
void hk_anti_angles(void* self,void* snapshot,const void* mi) {
    if(const auto anti=std::atomic_load(&g_anti))snapshot=reinterpret_cast<void*>(anti->replay_angles(reinterpret_cast<uintptr_t>(self),reinterpret_cast<uintptr_t>(snapshot)));
    orig_anti_angles(self,snapshot,mi);
}
void hk_anti_navigation(void* self,void* snapshot,const void* mi) {
    if(const auto anti=std::atomic_load(&g_anti))snapshot=reinterpret_cast<void*>(anti->replay_navigation(reinterpret_cast<uintptr_t>(self),reinterpret_cast<uintptr_t>(snapshot)));
    orig_anti_navigation(self,snapshot,mi);
}

void hk_aim_capture(void* self, const void* mi) {
    if(const auto anti=std::atomic_load(&g_anti);anti&&anti->predicting()){orig_aim_capture(self,mi);return;}
    const auto aim = std::atomic_load(&g_aim);
    if(const auto t=std::atomic_load(&g_trigger_unity))if(const auto runtime=std::atomic_load(&g_trigger))t->prepare(*runtime,reinterpret_cast<uintptr_t>(self));
    const auto original=[&] {
        if(aim)aim->capture(reinterpret_cast<uintptr_t>(self),[&]{orig_aim_capture(self,mi);});
        else orig_aim_capture(self,mi);
    };
    const auto anti=std::atomic_load(&g_anti);
    if(const auto third=std::atomic_load(&g_third);third&&(!anti||!anti->predicting()))third->capture(reinterpret_cast<uintptr_t>(self),original);
    else original();
}

void hk_chams_pre(void* camera,const void* mi){
    orig_chams_pre(camera,mi);
    const auto cam=reinterpret_cast<uintptr_t>(camera);
    if(const auto anti=std::atomic_load(&g_anti);anti&&anti->predicting())return;
    const auto backend=std::atomic_load(&g_chams_unity);const auto runtime=std::atomic_load(&g_chams);
    if(!backend||!runtime||!backend->handles_camera(cam))return;game::ChamsFrame frame;
    try{if(backend->frame(cam,frame))runtime->begin_frame(frame);}
    catch(...){runtime->invalidate();}
}
void hk_chams_post(void* camera,const void* mi){
    const auto cam=reinterpret_cast<uintptr_t>(camera);
    const auto backend=std::atomic_load(&g_chams_unity);const auto pending=std::atomic_load(&g_chams);
    const bool handled=backend&&pending&&backend->handles_camera(cam);
    struct End {std::shared_ptr<game::ChamsRuntime> runtime;~End(){if(runtime)runtime->end_frame();}} end{handled?pending:nullptr};
    orig_chams_post(camera,mi);
    if(!handled)return;
    if(const auto anti=std::atomic_load(&g_anti);anti&&anti->predicting())return;
    game::ChamsFrame frame;
    if(backend->frame(cam,frame))pending->render(frame);
    else pending->invalidate();
}

void hk_third_camera(void* self,const void* mi) {
    const auto anti=std::atomic_load(&g_anti);
    const bool active = !anti || !anti->predicting();
    if (active) game::apply_viewmodel();   // Nuar sub_2631EA0 calls sub_262EA30 before spr.LateTick updates the camera
    if (const auto third=std::atomic_load(&g_third);third&&active) {third->on_camera(reinterpret_cast<uintptr_t>(self));game::shot_probe::set_third_person(third->third_models());}
    orig_third_camera(self,mi);
    // spr.LateTick has just set the base FOV from yio+0x48. Apply menu camera effects and remove_scope_zoom after it.
    if (active) {
        uint64_t yio = 0, spr_cam = 0;
        float base_fov = 0.0f;
        if (self && platform::read_u64(reinterpret_cast<uintptr_t>(self) + build::kSpr_CameraData, yio) && yio) {
            platform::read_bytes(static_cast<uintptr_t>(yio + build::kYio_Fov), &base_fov, sizeof base_fov);
            if (platform::read_u64(reinterpret_cast<uintptr_t>(self) + 0x20, spr_cam) && spr_cam) {
                if (const auto chams_u = std::atomic_load(&g_chams_unity))
                    chams_u->observe_camera(static_cast<uintptr_t>(yio), static_cast<uintptr_t>(spr_cam));
            }
        }
        game::observe_main_yio(static_cast<uintptr_t>(yio));
        game::apply_camera_recoil_offset(reinterpret_cast<uintptr_t>(self), static_cast<uintptr_t>(yio));
        if (g_camfx) {
            const auto source = std::atomic_load(&g_source);
            const bool boe_scoped = source && source->stats().local_scoped.load(std::memory_order_relaxed);
            const bool scoped = game::local_scoped_for_camera(static_cast<uintptr_t>(yio), boe_scoped);
            g_camfx->on_tick(g_api.main_camera_managed(), scoped, base_fov);
        }
    }
}
void hk_animation(void* self,const void* mi) {
    game::observe_local_animation(reinterpret_cast<uintptr_t>(self));   // the local PlayerAnimationData, for the weapon-sway hooks
    if(const auto chams_u=std::atomic_load(&g_chams_unity))chams_u->observe_animation(reinterpret_cast<uintptr_t>(self));
    if(const auto anti=std::atomic_load(&g_anti);anti&&anti->predicting()){orig_animation(self,mi);return;}
    const auto original=[&] { game::skin_animation(self,[&] { orig_animation(self,mi); }); };
    if (const auto third=std::atomic_load(&g_third)) third->animate(reinterpret_cast<uintptr_t>(self),original);
    else original();
}

void hk_aim_command(void* self, void* command, const void* mi) {
    orig_aim_command(self, command, mi);
    if(const auto anti=std::atomic_load(&g_anti);anti&&anti->predicting())return;
    game::movement_observe_command(reinterpret_cast<uintptr_t>(command));
    if(const auto t=std::atomic_load(&g_trigger_unity))t->observe(reinterpret_cast<uintptr_t>(self),reinterpret_cast<uintptr_t>(command));
    if (const auto aim = std::atomic_load(&g_aim))
        aim->observe_command(reinterpret_cast<uintptr_t>(self), reinterpret_cast<uintptr_t>(command));
    const auto anti=std::atomic_load(&g_anti);
    if(const auto third=std::atomic_load(&g_third);third&&(!anti||!anti->predicting()))third->on_command(reinterpret_cast<uintptr_t>(self),reinterpret_cast<uintptr_t>(command));
}

void draw_aim_feedback(int width, int height) {
    const auto aim = std::atomic_load(&g_aim);
    if (!aim || !g_aim_config.enabled) return;
    const auto feedback = aim->feedback();
    const uint64_t now = game::now_ms();
    if (!feedback || now < feedback->timestamp_ms || now-feedback->timestamp_ms > 250) return;
    if (!feedback->has_settings || !(feedback->config == g_aim_config)) return;
    auto* draw = ImGui::GetBackgroundDrawList();
    const float scale_x = feedback->viewport.x > 0 ? float(width)/feedback->viewport.x : 1;
    const float scale_y = feedback->viewport.y > 0 ? float(height)/feedback->viewport.y : 1;
    auto resolve_indicator_color = [&](const std::array<float, 4>& base, bool rainbow, float sat, float val) -> ImU32 {
        if (!rainbow) return ImGui::ColorConvertFloat4ToU32({base[0], base[1], base[2], base[3]});
        const float hue = std::fmod(float(now % 3600u) / 3600.f, 1.0f);
        float r = 1.f, g = 1.f, b = 1.f;
        ImGui::ColorConvertHSVtoRGB(hue, std::clamp(sat, 0.f, 1.f), std::clamp(val, 0.f, 1.f), r, g, b);
        return ImGui::ColorConvertFloat4ToU32({r, g, b, base[3]});
    };
    if (g_aim_config.draw_fov && g_aim_config.area == 0 && feedback->fov_contour.size() == 64) {
        ImVec2 points[64];
        for (size_t i = 0; i < 64; ++i) points[i] = {feedback->fov_contour[i].x*scale_x, feedback->fov_contour[i].y*scale_y};
        draw->AddPolyline(points, 64, resolve_indicator_color(g_aim_config.fov_color, g_aim_config.fov_rainbow, g_aim_config.fov_rainbow_sat, g_aim_config.fov_rainbow_val), ImDrawFlags_Closed, 1.5f);
    }
    if (g_aim_config.draw_target && feedback->point_on_screen) {
        draw->AddCircleFilled({feedback->point.x*scale_x, feedback->point.y*scale_y}, 3.0f, resolve_indicator_color(g_aim_config.target_color, g_aim_config.target_rainbow, g_aim_config.target_rainbow_sat, g_aim_config.target_rainbow_val), 16);
    }
    static std::string last_problem;
    const std::string problem = feedback->state == aim::State::UnavailableSetting
        ? "Aim: настройка ещё не восстановлена — " + nuar::aim_setting_label(g_menu->model(),feedback->reason)
        : feedback->state == aim::State::InvalidFrame && !feedback->reason.empty()
            ? "Aim: " + feedback->reason : "";
    if (!problem.empty() && problem != last_problem) g_menu->set_status(problem, now);
    last_problem = problem;
}

// Forward input outside the menu unchanged.
jboolean hk_inject(JNIEnv* env, jobject thiz, jobject ev, jint flags) {
    platform::clipboard_init(env);
    if (g_menu && g_touch.on_event(env, ev)) return JNI_TRUE;
    return orig_inject(env, thiz, ev, flags);
}

EGLContext g_ctx = EGL_NO_CONTEXT;
bool g_imgui_ready = false;

void shutdown_imgui() {
    if (!g_imgui_ready) return;
    if (g_menu) g_menu->gl_context_lost();
    g_post.drop_gl();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui::DestroyContext();
    g_imgui_ready = false;
}

bool init_imgui(float height) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    ImFontConfig fc;
    fc.SizePixels = std::max(14.0f, height / 45.0f);
    // ESP text: a system font with Cyrillic (nicknames), the built-in ASCII font only when none can be read
    ImFont* base = nullptr;
    for (const char* path : {"/system/fonts/Roboto-Regular.ttf", "/system/fonts/RobotoStatic-Regular.ttf", "/system/fonts/DroidSans.ttf"}) {
        if (access(path, R_OK) != 0) continue;
        ImFontConfig rc;
        rc.SizePixels = fc.SizePixels;
        base = io.Fonts->AddFontFromFileTTF(path, fc.SizePixels, &rc);
        if (base) { LOGI("esp font: %s", path); break; }
    }
    if (!base) io.Fonts->AddFontDefault(&fc);
    if (g_menu) g_menu->attach_fonts();   // before the first frame: the atlas must not change between NewFrame and Render
    if (!ImGui_ImplOpenGL3_Init("#version 300 es")) { ImGui::DestroyContext(); return false; }
    g_imgui_ready = true;
    return true;
}

void render_overlay(EGLDisplay d, EGLSurface s) {
    static uint32_t frames = 0;
    ++frames;
    EGLint w = 0, h = 0;
    if (!eglQuerySurface(d, s, EGL_WIDTH, &w) || !eglQuerySurface(d, s, EGL_HEIGHT, &h) || w <= 0 || h <= 0) {
        if (frames == 1 || frames % 600 == 0) LOGW("swap #%u: eglQuerySurface failed or empty (w=%d h=%d)", frames, w, h);
        return;
    }
    const EGLContext ctx = eglGetCurrentContext();
    if (ctx == EGL_NO_CONTEXT) { if (frames == 1 || frames % 600 == 0) LOGW("swap #%u: no current EGL context", frames); return; }
    if (ctx != g_ctx) { shutdown_imgui(); g_ctx = ctx; LOGI("swap #%u: EGL context %p, surface %dx%d", frames, ctx, w, h); }   // the game may recreate its GL context
    if (!g_imgui_ready) {
        const bool ok = init_imgui(float(h));
        LOGI("ImGui init %s (GL_VERSION=%s)", ok ? "ok" : "FAILED", reinterpret_cast<const char*>(glGetString(GL_VERSION)));
        if (!ok) return;
    }
    if (frames % 600 == 0) LOGI("swap #%u alive, %dx%d", frames, w, h);
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(float(w), float(h));
    io.DeltaTime = 1.0f / 60.0f;
    for (const platform::TouchEvent& e : g_touch.drain()) {
        io.AddMousePosEvent(e.x, e.y);
        if (e.kind == platform::TouchEvent::Down) io.AddMouseButtonEvent(0, true);
        else if (e.kind == platform::TouchEvent::Up) { io.AddMouseButtonEvent(0, false); io.AddMousePosEvent(-FLT_MAX, -FLT_MAX); }
    }
    ImGui_ImplOpenGL3_NewFrame();
    ImGui::NewFrame();
    const auto source = std::atomic_load(&g_source);
    if (source) source->selftest_tick(float(w), float(h));
    if (g_menu) {
        static uint32_t mf = 0; if (++mf == 3) LOGI("menu first frames ok");
        const nuar::Action act = g_menu->draw(io.DisplaySize, game::now_ms());
        if (act == nuar::Action::Reset) { g_menu->store().reset(); g_menu->set_status("defaults restored", game::now_ms()); }
        (void)act;
        nuar::apply_to_config(g_menu->store(), g_cfg);
        nuar::apply_to_world_fx(g_menu->store(), g_fx);
        if (source) {
            source->set_skeleton_enabled(g_cfg.skeleton);
            source->set_hitboxes_enabled(g_cfg.hitboxes);
            source->set_grenades_enabled(g_cfg.enabled && g_cfg.grenade_helper, g_cfg.grenade_active_smoke, g_cfg.grenade_active_flame);
            source->set_footsteps_config(g_cfg.enabled && g_cfg.footsteps, g_cfg.footstep_duration, g_cfg.footstep_radius);
            source->set_visual_fx_config(
                g_cfg.enabled && g_cfg.trails, g_cfg.trail_duration,
                g_cfg.enabled && g_cfg.jump_circles, g_cfg.jump_circle_on_landing != 0, g_cfg.jump_circle_duration, g_cfg.jump_circle_radius,
                g_cfg.backtrack != 0, g_cfg.backtrack_duration, g_cfg.backtrack_copies,
                g_cfg.afterimage != 0, g_cfg.afterimage_duration);
        }
        game::set_grenade_helper_enabled(g_cfg.enabled && g_cfg.grenade_helper);
        if (g_camfx) g_camfx->publish(g_fx);
        game::set_wallbang_enabled(g_fx.wallbang);
        game::set_hit_sound_mode(g_cfg.hit_sound);
        game::publish_view_effects({g_menu->store().b("cam.no_flash"), g_menu->store().b("cam.no_smoke")});
        game::publish_camera_effects({g_menu->store().b("cam.no_scope"), g_menu->store().b("cam.no_shake"), g_menu->store().b("cam.no_sway")});   // Camera -> "Disable effects": scope overlay, camera shake, weapon sway
        game::publish_viewmodel({g_fx.viewmodel_x, g_fx.viewmodel_y, g_fx.viewmodel_z, g_fx.viewmodel_fov, g_fx.viewmodel_fov_deg});
        {   // Misc -> Movement. misc.movement.strength has no menu control: full strength (100).
            movement::Settings m;
            m.enabled = g_menu->store().b("msc.strafe"); m.strength = 100.0f;
            m.auto_jump = g_menu->store().b("msc.bhop"); m.edge_jump = g_menu->store().b("msc.edge"); m.fast_stop = g_menu->store().b("msc.stop");
            game::publish_movement(m);
        }
        {   // Misc -> Match / Spoof (autoaccept, fake ping, fake name).
            const auto& st = g_menu->store();
            game::MiscFeaturesConfig mf;
            mf.autoaccept = st.b("msc.autoaccept");
            mf.fake_ping_enabled = st.b("msc.fake_ping");
            mf.fake_ping_mode = int(std::lround(st.f("msc.fake_ping.mode", 0.f)));
            const float pms = st.f("msc.fake_ping.ms", 0.f);
            mf.fake_ping_ms = static_cast<uint32_t>(std::clamp(std::lround(std::isfinite(pms) ? pms : 0.f), 0l, 500l));
            mf.fake_name_enabled = st.b("msc.fake_name");
            mf.fake_name_color_on = st.b("msc.fake_name.coloron");
            if (const auto* col = st.find("msc.fake_name.color")) mf.fake_name_color = col->v;
            game::publish_misc_features(mf);
        }
        if(const auto chams=std::atomic_load(&g_chams))chams->publish(nuar::chams_from_store(g_menu->store()));
        const auto angle_config=nuar::third_angles_from_store(g_menu->store());
        if(const auto anti=std::atomic_load(&g_anti))anti->publish(angle_config);
        if (const auto third=std::atomic_load(&g_third))
            third->publish({g_fx.third_person,g_fx.knife_first_person,g_fx.camera_distance,g_fx.shoulder_offset},angle_config);
        if (const auto aim = std::atomic_load(&g_aim)) {
            const auto feedback = aim->feedback();
            const uint64_t now = game::now_ms();
            const uint8_t weapon = feedback && feedback->weapon_known && now >= feedback->timestamp_ms
                && now-feedback->timestamp_ms <= 250 ? feedback->weapon_id : 0;
            const auto profile = g_menu->aim_profile_for_weapon(game::weapon_name(weapon));
            g_aim_config = nuar::aim_config_from_store(profile.store);
            g_aim_config.profile_id = profile.id;
            g_aim_config.weapon_id = weapon;
            aim->publish(g_aim_config, now);
            game::publish_auto_stop(g_aim_config.unavailable_setting.empty() ? g_aim_config.auto_stop : movement::AutoStopConfig{});
            auto trigger_config=nuar::trigger_from_store(profile.store);trigger_config.weapon_id=weapon;trigger_config.profile_id=profile.id;
            if(trigger_config.enabled&&!weapon)trigger_config.unavailable="Ожидание профиля оружия";
            if(const auto trigger=std::atomic_load(&g_trigger))trigger->publish(trigger_config);
            const bool fresh = feedback && now >= feedback->timestamp_ms && now-feedback->timestamp_ms <= 250;
            const std::string status = nuar::aim_status_text(g_menu->model(),g_aim_config,
                fresh && feedback->has_settings ? &feedback->config : nullptr,
                fresh ? feedback->state : aim::State::Disabled, fresh ? feedback->reason : "");
            const auto runtime_trigger=std::atomic_load(&g_trigger);
            g_menu->set_aim_runtime_status(profile.id,status+(runtime_trigger?std::string(" · ")+nuar::trigger_status(runtime_trigger->status())+(runtime_trigger->status()==trigger::Status::Unavailable&&!trigger_config.unavailable.empty()?std::string(" (")+trigger_config.unavailable+")":""):""));
        }
        const float gp_raw = g_menu->store().f("skn.gloves_pattern", 0.f);
        const float gp = std::clamp(std::isfinite(gp_raw) ? gp_raw : 0.f, 0.f, 1.f);
        if (g_menu->skin_revision() != g_skin_revision || gp != g_gloves_pattern) {
            g_skin_revision = g_menu->skin_revision();
            g_gloves_pattern = gp;
            std::vector<game::SkinAssignment> list;
            for (const auto& a : g_menu->applied_skins()) list.push_back({a.weapon, a.definition});
            if (!g_skins.publish(list)) LOGW("skin table rejected (%zu entries)", list.size());
            else {
                std::string pairs;
                for (const auto& a : list) pairs += " " + std::to_string(unsigned(a.weapon)) + ":" + std::to_string(a.definition);
                LOGI("skin table: %zu weapons [weapon:definition]%s", list.size(), pairs.c_str());
            }
            const auto& ch = g_menu->applied_character();
            const game::CharacterLoadout loadout{ch.gloves, gp, ch.agent_t, ch.agent_ct};
            if (!g_character_skins.publish(loadout)) LOGW("character skin loadout rejected");
            else LOGI("character skins: gloves=%u pattern=%.2f agent_t=%u agent_ct=%u", ch.gloves, gp, ch.agent_t, ch.agent_ct);
        }
        const auto rects = g_menu->capture_rects();
        g_touch.set_capture_rects(rects.data(), int(rects.size()));
    }
    const int n = esp::render(ImGui::GetBackgroundDrawList(), io.DisplaySize, game::now_ms(), g_cfg, g_buf);
    draw_aim_feedback(w, h);
    {   // weather, custom crosshair, wallbang indicator and 2D radar, on top of the ESP
        static uint64_t last_ms = 0;
        const uint64_t now = game::now_ms();
        const float dt = last_ms ? float(now - last_ms) / 1000.0f : 0.016f;
        last_ms = now;
        g_weather.update(dt, io.DisplaySize, g_fx);
        g_weather.draw(ImGui::GetBackgroundDrawList(), io.DisplaySize, g_fx);
        esp::draw_crosshair(ImGui::GetBackgroundDrawList(), io.DisplaySize, g_fx, source && source->stats().local_scoped.load(std::memory_order_relaxed));
        if (g_fx.wallbang) {
            const auto wb = game::read_wallbang_snapshot(now);
            esp::draw_wallbang_indicator(ImGui::GetBackgroundDrawList(), io.DisplaySize, g_fx, wb.status, wb.falloff, wb.surface_type, wb.thickness);
        }
        if (g_fx.radar) {
            if (const auto snap = g_buf.latest(); snap && esp::snapshot_usable(*snap, now))
                esp::draw_radar(ImGui::GetBackgroundDrawList(), io.DisplaySize, g_fx, g_cfg, *snap);
        }
    }
    if (g_debug && source) {
        char b[160];
        const auto& st = source->stats();
        std::snprintf(b, sizeof b, "espFULL  drawn=%d  local=%u players=%u ok=%u rej=%u nocam=%u struct=%uus val=%uus  touch seen=%u menu=%u", n, st.local_calls.load(), st.tracked_remote.load(), st.accepted_remote.load(), st.rejected_remote.load(), st.no_camera.load(), st.scan_ms.load(), st.scans.load(), g_touch.seen(), g_touch.swallowed());
        ImGui::GetBackgroundDrawList()->AddText({8, 8}, 0xFF00FFFFu, b);
    }
    ImGui::Render();
    if (frames == 120 || frames % 1200 == 0) {
        GLint fb = -1, vp[4] = {0}, sc[4] = {0}; GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST), blend = glIsEnabled(GL_BLEND);
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fb); glGetIntegerv(GL_VIEWPORT, vp); glGetIntegerv(GL_SCISSOR_BOX, sc);
        GLboolean m[4]; glGetBooleanv(GL_COLOR_WRITEMASK, m);
        const ImDrawData* dd = ImGui::GetDrawData();
        LOGI("gl: fb=%d viewport=%d,%d,%d,%d scissor=%d box=%d,%d,%d,%d blend=%d colormask=%d%d%d%d err=0x%x drawlists=%d verts=%d", fb, vp[0], vp[1], vp[2], vp[3], int(scissor), sc[0], sc[1], sc[2], sc[3], int(blend), m[0], m[1], m[2], m[3], glGetError(), dd->CmdListsCount, dd->TotalVtxCount);
    }
    // The game may leave colour writes disabled when it calls eglSwapBuffers (measured: GL_COLOR_WRITEMASK = 0000); ImGui does not reset it.
    g_post.apply(w, h, g_fx);   // colour grading / bloom / night / fullbright / world tint on the finished game frame (before the overlay is drawn)
    GLboolean saved_mask[4];
    glGetBooleanv(GL_COLOR_WRITEMASK, saved_mask);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glColorMask(saved_mask[0], saved_mask[1], saved_mask[2], saved_mask[3]);
}

EGLBoolean hk_swap(EGLDisplay d, EGLSurface s) {
    render_overlay(d, s);
    return orig_swap(d, s);
}

std::string read_file(const char* p) {
    std::ifstream f(p);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

void bootstrap() {
    LOGI("waiting for %s", build::kModule);
    for (int i = 0; i < 1200 && !platform::find_module(build::kModule, g_unity); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(200));
    if (!g_unity.base) { LOGE("%s did not appear, giving up", build::kModule); return; }
    std::this_thread::sleep_for(std::chrono::seconds(2));  // let il2cpp finish initialising before we touch it
    std::string why;
    const bool keep_nuar = has_control("espfull.keepnuar");   // observe-only run next to a working Nuar (see espfull.observe)
    if (!platform::verify_build(g_unity, why, keep_nuar)) { LOGE("wrong game build, ESP not started: %s", why.c_str()); return; }
    LOGI("build verified, libunity base=%p", reinterpret_cast<void*>(g_unity.base));
    if (!has_control("espfull.nohide")) {
        std::string hide_why;
        if (platform::hide_self_mappings(hide_why)) LOGI("self mappings hidden");
        else LOGW("hide_self_mappings skipped: %s", hide_why.c_str());
    }
    if(!keep_nuar&&!has_control("espfull.selftest")&&!has_control("espfull.nobypass"))game::start_archive_bypass(g_unity.base,g_unity.extent);

    esp::apply_defaults(g_cfg);
    if (has_control("espfull.cfg")) {
        std::string err;
        const std::string path = control_file("espfull.cfg");
        const int n = esp::load_config_text(g_cfg, read_file(path.c_str()), &err);
        LOGI("config %s: %d keys applied", path.c_str(), n);
        if (!err.empty()) LOGW("config problems:\n%s", err.c_str());
    }
    g_debug = has_control("espfull.debug");
    g_api.init(g_unity);
    const auto source = std::make_shared<game::WorldSource>(g_api, g_buf);
    std::shared_ptr<game::ThirdPersonRuntime> third_runtime;
    std::shared_ptr<game::AntiAimRuntime> anti_runtime;
    if (!keep_nuar && !has_control("espfull.selftest")) {
        std::atomic_store(&g_aim, std::make_shared<game::AimRuntime>(g_unity, g_api));
        anti_runtime=std::make_shared<game::AntiAimRuntime>(game::make_unity_anti_aim_api(g_unity.base));
        game::set_command_edit_callback([](uintptr_t command){ if(const auto a=std::atomic_load(&g_anti))a->resync(command); });
        auto third_api=game::make_unity_third_api(g_unity.base,g_api);
        const std::weak_ptr<game::AntiAimRuntime> weak_anti=anti_runtime;
        third_api.observe_command=[weak_anti](uintptr_t command,uintptr_t pawn){if(auto a=weak_anti.lock())a->on_command(command,pawn);};
        third_api.reset_angles=[weak_anti]{if(auto a=weak_anti.lock())a->reset();};
        third_api.prepare_angles=[weak_anti](const third::AngleIdentity& id,uintptr_t command,uintptr_t history,uint32_t tick,third::Angles angles,uint64_t revision){
            if(auto a=weak_anti.lock())return a->prepare(id,command,history,tick,angles,revision);return false;};
        third_runtime=std::make_shared<game::ThirdPersonRuntime>(std::move(third_api));
        // Install the pose callback before publishing either runtime to hooks.
        const std::weak_ptr<game::ThirdPersonRuntime> weak_third=third_runtime;
        anti_runtime->set_pose_guard([weak_third](uintptr_t simulation,const std::function<void()>& original){
            if(auto t=weak_third.lock())return t->preserve_pose(simulation,original);return false;});
    }
    if (!has_control("espfull.nocamfx")) g_camfx = std::make_unique<game::CameraFx>([] { auto a = game::make_unity_camera_api(g_unity, [] { return g_api.main_camera_managed(); }); a.log = [](const char* s) { LOGI("%s", s); }; return a; }());   // FOV / stretch / fog
    source->set_unity_base(g_unity.base);
    source->enable_selftest(has_control("espfull.selftest"));
    source->enable_net_dump(has_control("espfull.netdump"));
    source->enable_watch(has_control("espfull.watch"));
    std::atomic_store(&g_source, source);

    g_menu = std::make_unique<nuar::Menu>(own_file("espfull_skins.pak"), own_file(""));
    nuar::init_store_from_config(g_menu->store(), g_cfg, has_control("espfull.cfg"));
    g_menu->init_persistence();   // interface settings + the autoload config (the config files replace the old espfull.menu)
    if (shadowhook_init(SHADOWHOOK_MODE_UNIQUE, false) != 0) { LOGE("shadowhook_init failed"); return; }
    // Required hooks commit together; failures undo all hooks installed here.
    void* stubs[22] = {};
    auto rollback = [&] {
        for (void*& st : stubs) if (st) { shadowhook_unhook(st); st = nullptr; }
        // A callback already in flight retains its own source/runtime owner.
        std::atomic_store(&g_source, std::shared_ptr<game::WorldSource>{});
        std::atomic_store(&g_aim, std::shared_ptr<game::AimRuntime>{});
        std::atomic_store(&g_third, std::shared_ptr<game::ThirdPersonRuntime>{});
        std::atomic_store(&g_anti, std::shared_ptr<game::AntiAimRuntime>{});
        std::atomic_store(&g_chams,std::shared_ptr<game::ChamsRuntime>{});
        std::atomic_store(&g_chams_unity,std::shared_ptr<game::ChamsUnity>{});
        std::atomic_store(&g_trigger,std::shared_ptr<game::TriggerRuntime>{});
        std::atomic_store(&g_trigger_unity,std::shared_ptr<game::TriggerUnity>{});
    };
    stubs[0] = shadowhook_hook_func_addr(reinterpret_cast<void*>(g_unity.base + build::kHookLocalPlayer), reinterpret_cast<void*>(hk_local), reinterpret_cast<void**>(&orig_local));
    if (!stubs[0]) { LOGE("hook apr.ouni failed: %s", shadowhook_to_errmsg(shadowhook_get_errno())); return rollback(); }
    void* egl = dlopen("libEGL.so", RTLD_NOW);
    void* swap = egl ? dlsym(egl, "eglSwapBuffers") : nullptr;
    stubs[2] = swap ? shadowhook_hook_func_addr(swap, reinterpret_cast<void*>(hk_swap), reinterpret_cast<void**>(&orig_swap)) : nullptr;
    if (!stubs[2]) { LOGE("eglSwapBuffers hook failed: %s", shadowhook_to_errmsg(shadowhook_get_errno())); return rollback(); }
    stubs[3] = shadowhook_hook_func_addr(reinterpret_cast<void*>(g_unity.base + build::kHookInjectEvent), reinterpret_cast<void*>(hk_inject), reinterpret_cast<void**>(&orig_inject));
    if (!stubs[3]) { LOGE("hook nativeInjectEvent failed: %s", shadowhook_to_errmsg(shadowhook_get_errno())); return rollback(); }
    if (std::atomic_load(&g_aim)) {
        stubs[1] = shadowhook_hook_func_addr(reinterpret_cast<void*>(g_unity.base + build::kHookAimCapture), reinterpret_cast<void*>(hk_aim_capture), reinterpret_cast<void**>(&orig_aim_capture));
        if (!stubs[1]) { LOGE("hook flt.azbg failed: %s", shadowhook_to_errmsg(shadowhook_get_errno())); return rollback(); }
        stubs[4] = shadowhook_hook_func_addr(reinterpret_cast<void*>(g_unity.base + build::kHookAimCommand), reinterpret_cast<void*>(hk_aim_command), reinterpret_cast<void**>(&orig_aim_command));
        if (!stubs[4]) { LOGE("hook kjn.bvdw failed: %s", shadowhook_to_errmsg(shadowhook_get_errno())); return rollback(); }
    }
    if (third_runtime) {
        stubs[5]=shadowhook_hook_func_addr(reinterpret_cast<void*>(g_unity.base+build::kHookThirdCamera),reinterpret_cast<void*>(hk_third_camera),reinterpret_cast<void**>(&orig_third_camera));
        if (!stubs[5]) { LOGE("hook ntp.ordq failed: %s",shadowhook_to_errmsg(shadowhook_get_errno())); return rollback(); }
        stubs[7]=shadowhook_hook_func_addr(reinterpret_cast<void*>(g_unity.base+build::kHookThirdFrame),reinterpret_cast<void*>(hk_third_frame),reinterpret_cast<void**>(&orig_third_frame));
        if(!stubs[7]) {LOGE("hook kvj.bzbk failed: %s",shadowhook_to_errmsg(shadowhook_get_errno()));return rollback();}
    }
    if (!keep_nuar && !has_control("espfull.selftest")) {
        stubs[6]=shadowhook_hook_func_addr(reinterpret_cast<void*>(g_unity.base+build::kHookAnimSync),reinterpret_cast<void*>(hk_animation),reinterpret_cast<void**>(&orig_animation));
        if (!stubs[6]) { LOGE("hook lqg.hmij failed: %s",shadowhook_to_errmsg(shadowhook_get_errno())); return rollback(); }
    }
    if(anti_runtime) {
        struct Hook {uint64_t rva;void* replacement;void** original;const char* name;};
        Hook hooks[]={
            {build::kAntiWrite,reinterpret_cast<void*>(hk_anti_write),reinterpret_cast<void**>(&orig_anti_write),"taq.Write"},
            {build::kAntiSpan,reinterpret_cast<void*>(hk_anti_span),reinterpret_cast<void**>(&orig_anti_span),"qnv.owxq"},
            {build::kAntiCopy,reinterpret_cast<void*>(hk_anti_copy),reinterpret_cast<void**>(&orig_anti_copy),"xws.ovfa"},
            {build::kAntiReplay,reinterpret_cast<void*>(hk_anti_replay),reinterpret_cast<void**>(&orig_anti_replay),"agk.bzgu"},
            {build::kAntiConsume,reinterpret_cast<void*>(hk_anti_consume),reinterpret_cast<void**>(&orig_anti_consume),"kvj.vmal"},
            {build::kAntiAngles,reinterpret_cast<void*>(hk_anti_angles),reinterpret_cast<void**>(&orig_anti_angles),"flt.vhzb"},
            {build::kAntiNavigation,reinterpret_cast<void*>(hk_anti_navigation),reinterpret_cast<void**>(&orig_anti_navigation),"cvt.vhzb"}};
        for(size_t i=0;i<7;++i) {
            auto& h=hooks[i];stubs[8+i]=shadowhook_hook_func_addr(reinterpret_cast<void*>(g_unity.base+h.rva),h.replacement,h.original);
            if(!stubs[8+i]){LOGE("anti aim hook %s failed: %s",h.name,shadowhook_to_errmsg(shadowhook_get_errno()));return rollback();}
        }
    }
    // Weapon skin (ubg.vhzb + WeaponMeta registry): optional and non-fatal.
    //   espfull.noskin     keep the hook out
    //   espfull.owner      optional: force the local OwnerId (decimal 0..255); otherwise it is derived from the local player object
    //   espfull.skindebug  log every (owner, weapon, meta id, skin) the hook sees, the derived owner and counters
    if (!has_control("espfull.noskin")) {
        int owner = -1;
        if (has_control("espfull.owner")) {
            const std::string t = read_file(control_file("espfull.owner").c_str());
            char* end = nullptr;
            const long v = std::strtol(t.c_str(), &end, 10);
            if (end != t.c_str() && v >= 0 && v <= 255) owner = int(v); else LOGW("espfull.owner: expected a number 0..255, ignored");
        }
        int mode = 0;   //   espfull.skinmode  one digit: 0 local player's system (default), 1 registry-entry owner, 2 every system (diagnostics)
        if (has_control("espfull.skinmode")) {
            const std::string t = read_file(control_file("espfull.skinmode").c_str());
            if (!t.empty() && t[0] >= '0' && t[0] <= '2') mode = t[0] - '0'; else LOGW("espfull.skinmode: expected 0, 1 or 2, ignored");
        }
        game::set_skin_observe(has_control("espfull.observe"));   // espfull.observe: log the weapon/registry/animation state, change nothing
        game::install_skin_hook(g_unity.base, &g_skins, owner, has_control("espfull.skindebug"), mode);
        // Install character hooks at startup (matches Nuar sub_271A928) so wqv is captured immediately on spawn.
        game::install_character_skin_hooks(g_unity.base, &g_character_skins, has_control("espfull.skindebug"));
    }
    // No-flash / no-smoke HUD effects (GrenadeBlindEffectView / GrenadeSmokeEffectView). Non-fatal; espfull.noviewfx keeps the hooks out.
    if (!keep_nuar && !has_control("espfull.selftest") && !has_control("espfull.noviewfx")) game::install_view_effects(g_unity.base);
    // Scope overlay / camera shake (SniperScopeComponent, CollimatorSightComponent, zah.LateTick, Animator.Play(int)). Non-fatal; espfull.nocameffx keeps the hooks out.
    if (!keep_nuar && !has_control("espfull.selftest") && !has_control("espfull.nocameffx")) game::install_camera_effects(g_unity.base);
    // Hit marker / damage text / hit log + audio source (byn.hnav, DamageData). Non-fatal; espfull.nohitfeed keeps the hook out.
    if (!keep_nuar && !has_control("espfull.selftest") && !has_control("espfull.nohitfeed")) {
        game::install_hit_feed(g_unity.base);
        game::install_hit_sound();
    }
    // Air strafe / auto jump (bni.baqa, bni.oaow). Non-fatal; espfull.nomove keeps the hooks out.
    if (!keep_nuar && !has_control("espfull.selftest") && !has_control("espfull.nomove")) game::install_movement(g_unity.base);
    if (!keep_nuar && !has_control("espfull.selftest") && !has_control("espfull.noprobe")) game::shot_probe::install(g_unity.base);
    // Fake ping (qnv.Write, pje.gvez), fake name (tbs.vfkd), autoaccept (td.OnStart, td.kwu). Non-fatal; espfull.nomisc keeps the hooks out.
    if (!keep_nuar && !has_control("espfull.selftest") && !has_control("espfull.nomisc")) game::install_misc_features(g_unity.base);
    // Bullet penetration (PenetrationConfiguration::Install + SurfaceCaster). Non-fatal; espfull.nowalls keeps the hook out.
    if (!keep_nuar && !has_control("espfull.selftest") && !has_control("espfull.nowalls")) game::install_penetration(g_unity.base);
    // Grenade helper (mrh + FullTracerArcController). Non-fatal; espfull.nogrenades keeps the hooks out.
    if (!keep_nuar && !has_control("espfull.selftest") && !has_control("espfull.nogrenades")) game::install_grenade_hooks(g_unity.base);
    // Publish only after every required hook succeeded. An autoloaded menu
    // config cannot switch a model during a partially installed/rolled back init.
    if(!keep_nuar&&!has_control("espfull.selftest")){
        auto backend=std::make_shared<game::ChamsUnity>(g_unity.base,g_api,own_file("chams_original.bundle"));
        auto runtime=std::make_shared<game::ChamsRuntime>(backend->api());
        stubs[15]=shadowhook_hook_func_addr(reinterpret_cast<void*>(g_unity.base+game::chams_native::PostRender),reinterpret_cast<void*>(hk_chams_post),reinterpret_cast<void**>(&orig_chams_post));
        if(stubs[15])stubs[16]=shadowhook_hook_func_addr(reinterpret_cast<void*>(g_unity.base+game::chams_native::PreRender),reinterpret_cast<void*>(hk_chams_pre),reinterpret_cast<void**>(&orig_chams_pre));
        if(stubs[15]&&stubs[16]){
            struct SoundHook {uint64_t rva;void* replacement;void** original;};
            SoundHook hooks[]={
                {game::chams_native::AudioStart,reinterpret_cast<void*>(hk_audio_start),reinterpret_cast<void**>(&orig_audio_start)},
                {game::chams_native::AudioParameter,reinterpret_cast<void*>(hk_audio_parameter),reinterpret_cast<void**>(&orig_audio_parameter)},
                {game::chams_native::Footstep,reinterpret_cast<void*>(hk_footstep),reinterpret_cast<void**>(&orig_footstep)},
                {game::chams_native::GunSound,reinterpret_cast<void*>(hk_gun_sound),reinterpret_cast<void**>(&orig_gun_sound)},
                {game::chams_native::GunParameter,reinterpret_cast<void*>(hk_gun_parameter),reinterpret_cast<void**>(&orig_gun_parameter)}};
            bool sound_ready=true;
            for(size_t i=0;i<5;++i){const auto& h=hooks[i];stubs[17+i]=shadowhook_hook_func_addr(reinterpret_cast<void*>(g_unity.base+h.rva),h.replacement,h.original);if(!stubs[17+i]){sound_ready=false;break;}}
            if(!sound_ready){for(int i=17;i<22;++i)if(stubs[i]){shadowhook_unhook(stubs[i]);stubs[i]=nullptr;}LOGW("chams: sound evidence hooks unavailable");}
            backend->sound_hooks_ready(sound_ready);
            std::atomic_store(&g_chams_unity,std::move(backend));std::atomic_store(&g_chams,std::move(runtime));
        }
        else {for(int i:{15,16})if(stubs[i]){shadowhook_unhook(stubs[i]);stubs[i]=nullptr;}LOGW("chams: camera hooks unavailable: %s",shadowhook_to_errmsg(shadowhook_get_errno()));}
    }
    if(!keep_nuar&&!has_control("espfull.selftest")){
        auto backend=std::make_shared<game::TriggerUnity>(g_unity.base,g_api,std::atomic_load(&g_aim));
        auto runtime=std::make_shared<game::TriggerRuntime>(backend->api());
        std::atomic_store(&g_trigger_unity,std::move(backend));std::atomic_store(&g_trigger,std::move(runtime));
    }
    std::atomic_store(&g_anti,std::move(anti_runtime));
    std::atomic_store(&g_third,std::move(third_runtime));
    LOGI("hooks installed: apr.ouni=%p eglSwapBuffers=%p nativeInjectEvent=%p selftest=%d", stubs[0], stubs[2], stubs[3], int(has_control("espfull.selftest")));
    LOGI("aim hooks: flt.azbg=%p kjn.bvdw=%p", stubs[1], stubs[4]);
    LOGI("anti aim: clone/serializer/span/copy/replay hooks installed=%d",bool(std::atomic_load(&g_anti)));
    LOGI("third person hooks: ntp.ordq=%p shared lqg.hmij=%p kvj.bzbk=%p",stubs[5],stubs[6],stubs[7]);
}

}  // namespace

__attribute__((constructor)) static void espfull_entry() { std::thread(bootstrap).detach(); }

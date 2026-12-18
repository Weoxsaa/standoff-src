
// ================================================================================
// Оригинал опубликован в @imguisource_bot
// TG: ImGui Source - @ImGui_Source_FIXNEY
// TG: shit src 🧨 - @il2cpp_src
// ================================================================================

#include "game/camera_fx.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
using namespace game;
struct Fake {
    std::vector<std::string> calls, logs;
    float fov = 60; Mat4 proj{}; bool fog = true; RawColor col{0.5f, 0.5f, 0.5f, 1}; float fs = 10, fe = 200; int mode = 3;
    uintptr_t main = 0x1000; bool custom = false;
    Fake() { reset_matrix(); }
    void reset_matrix() { proj = Mat4{}; proj.m[0] = 0.8f; proj.m[5] = 1.4f; proj.m[10] = -1.002f; proj.m[11] = -1.0f; proj.m[14] = -0.2f; custom = false; }
    CameraApi api() {
        CameraApi a;
        a.is_main_camera = [this](uintptr_t c) { return c == main; };
        a.get_fov = [this](uintptr_t) { return fov; };
        a.set_fov = [this](uintptr_t, float v) { calls.push_back("fov=" + std::to_string(int(v))); fov = v; };   // Unity: a custom projection stays
        a.get_projection = [this](uintptr_t) { return proj; };
        a.set_projection = [this](uintptr_t, const Mat4& m) { calls.push_back("proj"); proj = m; custom = true; };
        a.reset_projection = [this](uintptr_t) { calls.push_back("reset"); reset_matrix(); };
        a.log = [this](const char* s) { logs.push_back(s); };
        a.get_fog = [this] { return fog; }; a.get_fog_color = [this] { return col; }; a.get_fog_start = [this] { return fs; }; a.get_fog_end = [this] { return fe; }; a.get_fog_mode = [this] { return mode; };
        a.set_fog = [this](bool v) { calls.push_back(v ? "fog_on" : "fog_off"); fog = v; };
        a.set_fog_color = [this](const RawColor& c) { calls.push_back("fogcol"); col = c; };
        a.set_fog_start = [this](float v) { calls.push_back("fogstart"); fs = v; };
        a.set_fog_end = [this](float v) { calls.push_back("fogend"); fe = v; };
        a.set_fog_mode = [this](int v) { calls.push_back("fogmode"); mode = v; };
        return a;
    }
};
int main() {
    { // Switching off FOV alone restores the last unmodified game value.
        Fake f; CameraFx fx(f.api()); esp::WorldFx w; w.fov=true;
        fx.publish(w); fx.on_tick(f.main); assert(f.fov==85);
        w.fov=false; fx.publish(w); fx.on_tick(f.main); assert(f.fov==60);
    }

    { // A fresh game FOV while active becomes the restoration value.
        Fake f;CameraFx fx(f.api());esp::WorldFx w;w.fov=true;
        fx.publish(w);fx.on_tick(f.main);f.fov=45;fx.on_tick(f.main);assert(f.fov==85);
        w.fov=false;fx.publish(w);fx.on_tick(f.main);assert(f.fov==45);
        w.fov=true;fx.publish(w);fx.on_tick(f.main);f.fov=50;
        w.fov=false;fx.publish(w);fx.on_tick(f.main);assert(f.fov==50); // do not overwrite a newer game write
    }
    { // A replacement camera cannot receive the previous camera's saved FOV.
        Fake f;CameraFx fx(f.api());esp::WorldFx w;w.fov=true;fx.publish(w);fx.on_tick(f.main);
        f.main=0x2000;f.fov=75;fx.on_tick(f.main);assert(f.fov==85);
        w.fov=false;fx.publish(w);fx.on_tick(f.main);assert(f.fov==75);
    }
    { // Re-enabling fog captures the current map values, not the first activation forever.
        Fake f;CameraFx fx(f.api());esp::WorldFx w;w.fog=true;fx.publish(w);fx.on_tick(f.main);
        w.fog=false;fx.publish(w);fx.on_tick(f.main);f.fs=30;f.fe=300;f.mode=2;
        w.fog=true;w.fog_start=500;w.fog_end=NAN;fx.publish(w);fx.on_tick(f.main);assert(f.fe>f.fs);
        w.fog=false;fx.publish(w);fx.on_tick(f.main);assert(f.fs==30&&f.fe==300&&f.mode==2);
    }
    Fake f; CameraFx fx(f.api());
    esp::WorldFx w;
    // nothing published: no Unity call. First tick with nothing enabled: ONE reset (an earlier copy may have left a custom projection), then silence.
    fx.on_tick(0x1000);
    fx.publish(w); fx.on_tick(0x1000); assert(f.calls == std::vector<std::string>({"reset"}));
    f.calls.clear(); fx.on_tick(0x1000); assert(f.calls.empty());
    // only the main camera is touched
    w.fov = true; fx.publish(w); fx.on_tick(0x2000); assert(f.calls.empty());
    fx.on_tick(0x1000); assert(f.calls.size() == 1 && f.calls[0] == "fov=85" && f.fov == 85.f && !f.custom);
    // stretch: FOV set, then the x scale divided by the factor (0.75 -> x1.333); the first application logs the values once
    f.calls.clear(); w.stretch = true; fx.publish(w); fx.on_tick(0x1000);
    assert(f.calls == std::vector<std::string>({"fov=85", "proj"}) && f.custom && std::fabs(f.proj.m[0] - 0.8f / 0.75f) < 1e-5f && f.logs.size() == 1);
    // next frame: reset first, then the same result (the scale never compounds)
    f.calls.clear(); fx.on_tick(0x1000);
    assert(f.calls == std::vector<std::string>({"reset", "fov=85", "proj"}) && std::fabs(f.proj.m[0] - 0.8f / 0.75f) < 1e-5f && f.logs.size() == 1);
    // stretch without fov: the game's own fov is kept
    w.fov = false; fx.publish(w); f.fov = 70; f.calls.clear(); fx.on_tick(0x1000); assert(f.calls == std::vector<std::string>({"reset","proj"}) && f.fov==70 && std::fabs(f.proj.m[0] - 0.8f / 0.75f) < 1e-5f);
    // stretch off while fov stays on: the custom projection is dropped with a reset
    w.fov = true; w.stretch = false; fx.publish(w); f.calls.clear(); fx.on_tick(0x1000);
    assert(f.calls == std::vector<std::string>({"reset", "fov=85"}) && !f.custom && std::fabs(f.proj.m[0] - 0.8f) < 1e-5f);
    // everything off after a stretch: reset once, then silent
    w.stretch = true; fx.publish(w); fx.on_tick(0x1000);
    w.fov = false; w.stretch = false; fx.publish(w); f.calls.clear(); fx.on_tick(0x1000); assert(f.calls == std::vector<std::string>({"reset","fov=70"}) && f.fov==70 && !f.custom);
    f.calls.clear(); fx.on_tick(0x1000); assert(f.calls.empty());
    // an insane matrix (NaN, zero, wrong shape) is never modified or written back; reported once
    w.stretch = true; fx.publish(w); f.proj.m[0] = NAN; f.calls.clear(); fx.on_tick(0x1000); assert(std::count(f.calls.begin(), f.calls.end(), "proj") == 0);
    f.reset_matrix(); f.proj.m[11] = 0.0f; f.calls.clear(); fx.on_tick(0x1000); assert(std::count(f.calls.begin(), f.calls.end(), "proj") == 0);
    f.reset_matrix(); f.calls.clear(); w.stretch = false; fx.publish(w); fx.on_tick(0x1000); f.calls.clear();
    // garbage fov from the game is never written back
    w.stretch = true; fx.publish(w); f.fov = 0.0f; f.calls.clear(); fx.on_tick(0x1000); assert(f.calls.empty()); f.fov = 70;
    w.stretch = false; fx.publish(w); fx.on_tick(0x1000); f.calls.clear();
    // fog: original state is saved once, all five values written, re-asserted only every ~90 ticks, restored when switched off
    w.fog = true; w.fog_color = {1, 0, 0, 1}; w.fog_start = 0; w.fog_end = 60; fx.publish(w);
    fx.on_tick(0x1000);
    assert(f.calls == std::vector<std::string>({"fogmode", "fogcol", "fogstart", "fogend", "fog_on"}) && f.fog && f.fs == 0 && f.fe == 60 && f.col.r == 1.f && f.mode == 1);
    f.calls.clear(); for (int i = 0; i < 80; ++i) fx.on_tick(0x1000); assert(f.calls.empty());
    for (int i = 0; i < 20; ++i) fx.on_tick(0x1000); assert(!f.calls.empty());
    f.calls.clear(); w.fog_end = 30; fx.publish(w); fx.on_tick(0x1000); assert(f.fe == 30);      // a changed value is applied at once
    w.fog = false; fx.publish(w); f.calls.clear(); fx.on_tick(0x1000);
    assert(f.fog == true && f.col.r == 0.5f && f.fs == 10 && f.fe == 200 && f.mode == 3);         // the map's own fog is back
    f.calls.clear(); fx.on_tick(0x1000); assert(f.calls.empty());
    // an end distance not beyond the start is pushed beyond it; NaN is replaced
    w.fog = true; w.fog_start = 50; w.fog_end = 10; fx.publish(w); fx.on_tick(0x1000); assert(f.fe > f.fs);
    {   // remove_scope_zoom without custom FOV: forces 60 deg while scoped, restores base FOV when unscoped or disabled
        Fake r; CameraFx rfx(r.api()); esp::WorldFx rw;
        rw.remove_scope_zoom = true; rfx.publish(rw);
        r.fov = 20.0f;
        rfx.on_tick(r.main, true, 20.0f);
        assert(std::fabs(r.fov - 60.0f) < 1e-4f);
        rfx.on_tick(r.main, false, 60.0f);
        assert(std::fabs(r.fov - 60.0f) < 1e-4f);
        r.fov = 20.0f;
        rfx.on_tick(r.main, true, 20.0f);
        assert(std::fabs(r.fov - 60.0f) < 1e-4f);
        rw.remove_scope_zoom = false; rfx.publish(rw);
        rfx.on_tick(r.main, true, 20.0f);
        assert(std::fabs(r.fov - 20.0f) < 1e-4f);
    }
    {   // custom FOV + base_fov_hint: scales zoom proportionally when remove_scope_zoom is off, keeps wanted FOV when on
        Fake r; CameraFx rfx(r.api()); esp::WorldFx rw;
        rw.fov = true; rw.fov_deg = 85.0f; rw.remove_scope_zoom = false; rfx.publish(rw);
        r.fov = 20.0f;
        rfx.on_tick(r.main, true, 20.0f);
        assert(r.fov > 20.0f && r.fov < 40.0f);
        rw.remove_scope_zoom = true; rfx.publish(rw);
        rfx.on_tick(r.main, true, 20.0f);
        assert(std::fabs(r.fov - 85.0f) < 1e-4f);
    }
    {   // Sky & Fullbright Unity callbacks: apply new values and cleanly restore map originals on disable.
        struct EnvFake : Fake {
            int cf = 1; uintptr_t sky_mat = 0x5000; RawColor sky_col{0.2f, 0.3f, 0.4f, 1.f};
            RawColor bg_col{0.05f, 0.06f, 0.07f, 1.f};
            int amode = 0; RawColor alight{0.1f, 0.1f, 0.15f, 1.f}; float aint = 1.0f;
            CameraApi full_api() {
                CameraApi a = api();
                a.get_clear_flags = [this](uintptr_t) { return cf; };
                a.set_clear_flags = [this](uintptr_t, int v) { cf = v; };
                a.get_bg_color = [this](uintptr_t, RawColor& out) { out = bg_col; return true; };
                a.set_bg_color = [this](uintptr_t, const RawColor& c) { bg_col = c; return true; };
                a.get_skybox = [this] { return sky_mat; };
                a.prop_to_id = [](const char* s) { return std::string(s) == "_Tint" ? 42 : 0; };
                a.has_mat_prop = [](uintptr_t, int p) { return p == 42; };
                a.get_mat_color = [this](uintptr_t, int) { return sky_col; };
                a.set_mat_color = [this](uintptr_t, int, const RawColor& c) { sky_col = c; };
                a.get_ambient_mode = [this] { return amode; };
                a.set_ambient_mode = [this](int m) { amode = m; };
                a.get_ambient_light = [this] { return alight; };
                a.set_ambient_light = [this](const RawColor& c) { alight = c; };
                a.get_ambient_intensity = [this] { return aint; };
                a.set_ambient_intensity = [this](float v) { aint = v; };
                return a;
            }
        } ef;
        CameraFx cfx(ef.full_api()); esp::WorldFx wf;
        wf.sky = true; wf.sky_color = {0.8f, 0.1f, 0.2f, 1.f}; wf.fullbright = true;
        cfx.publish(wf); cfx.on_tick(ef.main);
        assert(std::fabs(ef.sky_col.r - 0.8f) < 1e-4f && ef.amode == 3 && ef.aint > 1.5f);
        // Solid-color sky mode (Nuar sub_26BAE2C): sets clearFlags=2 and native backgroundColor, restores on disable.
        wf.sky_mode = 1; wf.sky_color = {0.1f, 0.4f, 0.9f, 1.f};
        cfx.publish(wf); cfx.on_tick(ef.main);
        assert(ef.cf == 2 && std::fabs(ef.bg_col.b - 0.9f) < 1e-4f);
        wf.sky = false; wf.fullbright = false; cfx.publish(wf); cfx.on_tick(ef.main);
        assert(ef.cf == 1 && std::fabs(ef.bg_col.b - 0.07f) < 1e-4f && std::fabs(ef.sky_col.r - 0.2f) < 1e-4f && ef.amode == 0 && std::fabs(ef.aint - 1.0f) < 1e-4f);
    }
    std::puts("camera_fx tests passed");
}

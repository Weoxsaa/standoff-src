
// ================================================================================
// Powered by @imguisource_bot | Channels: @ImGui_Source_FIXNEY, @il2cpp_src
// ================================================================================

#include "hit_sound.h"

#include <atomic>
#include <cerrno>
#include <semaphore.h>
#include <thread>

#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>

#include "../core/hit_sound.h"
#include "../platform/log.h"

namespace game {
namespace {

std::atomic<int> g_mode{0};
std::atomic<bool> g_installed{false};
std::atomic<bool> g_stop{false};
std::atomic<uint32_t> g_pending{0};
sem_t g_sem;
bool g_sem_ready = false;
std::thread g_worker;

struct PlayerState {
    SLObjectItf engine_obj = nullptr;
    SLEngineItf engine = nullptr;
    SLObjectItf mix_obj = nullptr;
    SLObjectItf player_obj = nullptr;
    SLPlayItf play = nullptr;
    SLAndroidSimpleBufferQueueItf queue = nullptr;
};

void destroy_player(PlayerState& s) {
    if (s.player_obj) { (*s.player_obj)->Destroy(s.player_obj); s.player_obj = nullptr; s.play = nullptr; s.queue = nullptr; }
    if (s.mix_obj) { (*s.mix_obj)->Destroy(s.mix_obj); s.mix_obj = nullptr; }
    if (s.engine_obj) { (*s.engine_obj)->Destroy(s.engine_obj); s.engine_obj = nullptr; s.engine = nullptr; }
}

bool init_opensl(PlayerState& s) {
    if (slCreateEngine(&s.engine_obj, 0, nullptr, 0, nullptr, nullptr) != SL_RESULT_SUCCESS) return false;
    if ((*s.engine_obj)->Realize(s.engine_obj, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS) { destroy_player(s); return false; }
    if ((*s.engine_obj)->GetInterface(s.engine_obj, SL_IID_ENGINE, &s.engine) != SL_RESULT_SUCCESS) { destroy_player(s); return false; }

    if ((*s.engine)->CreateOutputMix(s.engine, &s.mix_obj, 0, nullptr, nullptr) != SL_RESULT_SUCCESS) { destroy_player(s); return false; }
    if ((*s.mix_obj)->Realize(s.mix_obj, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS) { destroy_player(s); return false; }

    SLDataLocator_AndroidSimpleBufferQueue loc_bufq{SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE, 2};
    SLDataFormat_PCM format_pcm{
        SL_DATAFORMAT_PCM,
        1,
        SL_SAMPLINGRATE_44_1,
        SL_PCMSAMPLEFORMAT_FIXED_16,
        SL_PCMSAMPLEFORMAT_FIXED_16,
        SL_SPEAKER_FRONT_CENTER,
        SL_BYTEORDER_LITTLEENDIAN,
    };
    SLDataSource audio_src{&loc_bufq, &format_pcm};

    SLDataLocator_OutputMix loc_outmix{SL_DATALOCATOR_OUTPUTMIX, s.mix_obj};
    SLDataSink audio_snk{&loc_outmix, nullptr};

    const SLInterfaceID ids[1] = {SL_IID_BUFFERQUEUE};
    const SLboolean req[1] = {SL_BOOLEAN_TRUE};
    if ((*s.engine)->CreateAudioPlayer(s.engine, &s.player_obj, &audio_src, &audio_snk, 1, ids, req) != SL_RESULT_SUCCESS) {
        destroy_player(s);
        return false;
    }
    if ((*s.player_obj)->Realize(s.player_obj, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS) { destroy_player(s); return false; }
    if ((*s.player_obj)->GetInterface(s.player_obj, SL_IID_PLAY, &s.play) != SL_RESULT_SUCCESS) { destroy_player(s); return false; }
    if ((*s.player_obj)->GetInterface(s.player_obj, SL_IID_BUFFERQUEUE, &s.queue) != SL_RESULT_SUCCESS) { destroy_player(s); return false; }
    (*s.play)->SetPlayState(s.play, SL_PLAYSTATE_PLAYING);
    return true;
}

void worker_main() {
    PlayerState st;
    if (!init_opensl(st)) {
        LOGW("hit_sound: OpenSL ES initialization failed; audio disabled");
        return;
    }
    LOGI("hit_sound: OpenSL ES player ready (%d presets)", hitsound::kPresetCount);

    while (!g_stop.load(std::memory_order_acquire)) {
        while (sem_wait(&g_sem) != 0 && errno == EINTR) {}
        if (g_stop.load(std::memory_order_acquire)) break;

        uint32_t req = g_pending.exchange(0, std::memory_order_acq_rel);
        if (!req) continue;
        const int mode = hitsound::normalize_mode(g_mode.load(std::memory_order_relaxed));
        if (mode == 0) continue;

        const hitsound::PcmView view = hitsound::pcm_view(mode);
        if (!view.data || view.size == 0) continue;
        // Clear pending buffer so rapid multi-hits play cleanly; view.data lives in immutable .rodata
        // until destroy_player() tears down OpenSL before library unload.
        (*st.queue)->Clear(st.queue);
        (*st.queue)->Enqueue(st.queue, view.data, SLuint32(view.size * sizeof(int16_t)));
    }
    if (st.queue) (*st.queue)->Clear(st.queue);
    (*st.play)->SetPlayState(st.play, SL_PLAYSTATE_STOPPED);
    destroy_player(st);
}

}  // namespace

void install_hit_sound() {
    bool expected = false;
    if (!g_installed.compare_exchange_strong(expected, true)) return;
    if (sem_init(&g_sem, 0, 0) != 0) {
        LOGW("hit_sound: sem_init failed");
        g_installed.store(false);
        return;
    }
    g_sem_ready = true;
    g_stop.store(false, std::memory_order_release);
    g_worker = std::thread(worker_main);
}

void shutdown_hit_sound() {
    if (!g_installed.exchange(false)) return;
    g_stop.store(true, std::memory_order_release);
    if (g_sem_ready) sem_post(&g_sem);
    if (g_worker.joinable()) g_worker.join();
    if (g_sem_ready) {
        sem_destroy(&g_sem);
        g_sem_ready = false;
    }
}

void set_hit_sound_mode(int32_t mode) {
    g_mode.store(hitsound::normalize_mode(mode), std::memory_order_relaxed);
}

void trigger_hit_sound() {
    if (!g_installed.load(std::memory_order_relaxed) || !g_sem_ready) return;
    if (hitsound::normalize_mode(g_mode.load(std::memory_order_relaxed)) == 0) return;
    if (g_pending.fetch_add(1, std::memory_order_release) == 0) {
        sem_post(&g_sem);
    }
}

}  // namespace game

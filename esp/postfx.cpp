
// ================================================================================
// -----------------[ TELEGRAM SOURCE ]-----------------
// * BOT:     t.me/imguisource_bot
// * CHANNEL: t.me/ImGui_Source_FIXNEY (ImGui Source)
// * CH 2:    t.me/il2cpp_src (shit src 🧨)
// -----------------------------------------------------
// ================================================================================

#include "postfx.h"

#include <cstdio>

#include "../platform/log.h"

namespace esp {

namespace {
const char* kVs = R"(#version 300 es
out vec2 vUv;
void main() {
    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    vUv = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
})";

const char* kFsMain = R"(#version 300 es
precision highp float;
uniform sampler2D uScene;
uniform sampler2D uBloom;
uniform vec4 uA;      // x lift, y night, z saturation, w contrast
uniform vec4 uB;      // x temperature, y tint (green/magenta), z bloom amount, w world tint strength
uniform vec3 uTint;
in vec2 vUv;
out vec4 o;
void main() {
    vec3 c = texture(uScene, vUv).rgb;
    c = pow(max(c, vec3(0.0)), vec3(1.0 / (1.0 + uA.x)));        // fullbright: lift the shadows
    c *= 1.0 + 0.35 * uA.x;
    vec3 envMul = mix(vec3(1.0), uTint, uB.w) * (1.0 - 0.60 * uA.y); // Nuar sub_26B9E10: tint * (1 - 0.6 * night)
    c *= envMul;
    c.r *= 1.0 + 0.25 * uB.x;  c.b *= 1.0 - 0.25 * uB.x;         // temperature
    c.g *= 1.0 - 0.25 * uB.y;  c.r *= 1.0 + 0.10 * uB.y;  c.b *= 1.0 + 0.10 * uB.y;   // tint
    float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = mix(vec3(l), c, uA.z);                                   // saturation
    c = (c - 0.5) * uA.w + 0.5;                                  // contrast
    c += texture(uBloom, vUv).rgb * uB.z;                        // bloom
    o = vec4(clamp(c, 0.0, 1.0), 1.0);
})";

const char* kFsBright = R"(#version 300 es
precision highp float;
uniform sampler2D uScene;
uniform float uThr;
in vec2 vUv;
out vec4 o;
void main() {
    vec3 c = texture(uScene, vUv).rgb;
    float l = max(c.r, max(c.g, c.b));
    o = vec4(c * max(l - uThr, 0.0) / max(l, 1e-3) / max(1.0 - uThr, 0.05), 1.0);
})";

const char* kFsBlur = R"(#version 300 es
precision highp float;
uniform sampler2D uTex;
uniform vec2 uDir;     // texel step of the pass
in vec2 vUv;
out vec4 o;
void main() {
    vec3 c = texture(uTex, vUv).rgb * 0.2270270270;
    c += (texture(uTex, vUv + uDir * 1.3846153846).rgb + texture(uTex, vUv - uDir * 1.3846153846).rgb) * 0.3162162162;
    c += (texture(uTex, vUv + uDir * 3.2307692308).rgb + texture(uTex, vUv - uDir * 3.2307692308).rgb) * 0.0702702703;
    o = vec4(c, 1.0);
})";

struct Saved {
    GLint prog = 0, fbd = 0, fbr = 0, active = 0, tex0 = 0, tex1 = 0, vp[4] = {0, 0, 0, 0}, vao = 0;
    GLboolean blend = 0, depth = 0, cull = 0, scissor = 0, stencil = 0, dither = 0, mask[4] = {1, 1, 1, 1};
    void save() {
        glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fbd);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &fbr);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
        glGetIntegerv(GL_VIEWPORT, vp);
        glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
        glActiveTexture(GL_TEXTURE0); glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex0);
        glActiveTexture(GL_TEXTURE1); glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex1);
        blend = glIsEnabled(GL_BLEND); depth = glIsEnabled(GL_DEPTH_TEST); cull = glIsEnabled(GL_CULL_FACE);
        scissor = glIsEnabled(GL_SCISSOR_TEST); stencil = glIsEnabled(GL_STENCIL_TEST); dither = glIsEnabled(GL_DITHER);
        glGetBooleanv(GL_COLOR_WRITEMASK, mask);
    }
    void restore() const {
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, GLuint(tex1));
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, GLuint(tex0));
        glActiveTexture(GLenum(active));
        glBindVertexArray(GLuint(vao));
        glUseProgram(GLuint(prog));
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, GLuint(fbd));
        glBindFramebuffer(GL_READ_FRAMEBUFFER, GLuint(fbr));
        glViewport(vp[0], vp[1], vp[2], vp[3]);
        auto set = [](GLenum cap, GLboolean on) { if (on) glEnable(cap); else glDisable(cap); };
        set(GL_BLEND, blend); set(GL_DEPTH_TEST, depth); set(GL_CULL_FACE, cull); set(GL_SCISSOR_TEST, scissor); set(GL_STENCIL_TEST, stencil); set(GL_DITHER, dither);
        glColorMask(mask[0], mask[1], mask[2], mask[3]);
    }
};
}  // namespace

GLuint PostFx::compile(const char* vs, const char* fs) {
    auto one = [](GLenum type, const char* src) -> GLuint {
        GLuint s = glCreateShader(type);
        glShaderSource(s, 1, &src, nullptr);
        glCompileShader(s);
        GLint ok = 0;
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) { char log[512]; glGetShaderInfoLog(s, sizeof log, nullptr, log); LOGE("postfx: shader compile failed: %s", log); glDeleteShader(s); return 0; }
        return s;
    };
    const GLuint v = one(GL_VERTEX_SHADER, vs), f = one(GL_FRAGMENT_SHADER, fs);
    if (!v || !f) { if (v) glDeleteShader(v); if (f) glDeleteShader(f); return 0; }
    GLuint p = glCreateProgram();
    glAttachShader(p, v); glAttachShader(p, f);
    glLinkProgram(p);
    glDeleteShader(v); glDeleteShader(f);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) { char log[512]; glGetProgramInfoLog(p, sizeof log, nullptr, log); LOGE("postfx: link failed: %s", log); glDeleteProgram(p); return 0; }
    return p;
}

bool PostFx::ensure(int w, int h, bool bloom) {
    if (!prog_main_) {
        prog_main_ = compile(kVs, kFsMain); prog_bright_ = compile(kVs, kFsBright); prog_blur_ = compile(kVs, kFsBlur);
        if (!prog_main_ || !prog_bright_ || !prog_blur_) { failed_ = true; return false; }
        const char* names[] = {"uScene", "uBloom", "uA", "uB", "uTint"};
        for (int i = 0; i < 5; ++i) u_main_[i] = glGetUniformLocation(prog_main_, names[i]);
        u_bright_[0] = glGetUniformLocation(prog_bright_, "uScene"); u_bright_[1] = glGetUniformLocation(prog_bright_, "uThr");
        u_blur_[0] = glGetUniformLocation(prog_blur_, "uTex"); u_blur_[1] = glGetUniformLocation(prog_blur_, "uDir");
    }
    auto make_tex = [](GLuint& t, int tw, int th) {
        if (!t) glGenTextures(1, &t);
        glBindTexture(GL_TEXTURE_2D, t);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, tw, th, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    };
    if (w != w_ || h != h_ || !scene_) {
        make_tex(scene_, w, h);
        w_ = w; h_ = h; bw_ = bh_ = 0;   // bloom targets follow
    }
    if (bloom && (bw_ == 0 || !fbo_[0])) {
        bw_ = std::max(w / 4, 16); bh_ = std::max(h / 4, 16);
        for (int i = 0; i < 2; ++i) {
            make_tex(tex_[i], bw_, bh_);
            if (!fbo_[i]) glGenFramebuffers(1, &fbo_[i]);
            glBindFramebuffer(GL_FRAMEBUFFER, fbo_[i]);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex_[i], 0);
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) { LOGE("postfx: bloom framebuffer incomplete"); failed_ = true; return false; }
        }
    }
    return true;
}

void PostFx::drop_gl() {
    prog_main_ = prog_bright_ = prog_blur_ = scene_ = 0;
    tex_[0] = tex_[1] = fbo_[0] = fbo_[1] = 0;
    w_ = h_ = bw_ = bh_ = 0;
    failed_ = false;
}

void PostFx::apply(int w, int h, const WorldFx& fx) {
    if (failed_ || w <= 0 || h <= 0 || !screen_pass_enabled(fx)) return;
    const PostParams p = compute_post_params(fx);
    const bool bloom = p.bloom > 0.0f;
    while (glGetError() != GL_NO_ERROR) {}
    Saved sv;
    sv.save();
    if (!ensure(w, h, bloom)) { sv.restore(); return; }
    glDisable(GL_BLEND); glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glDisable(GL_SCISSOR_TEST); glDisable(GL_STENCIL_TEST); glDisable(GL_DITHER);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glBindVertexArray(0);
    // 1. the finished frame -> texture
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, scene_);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, GLuint(sv.fbr));
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, w, h);
    if (glGetError() != GL_NO_ERROR) { LOGE("postfx: copying the frame failed (multisampled or unreadable framebuffer?): effect disabled"); failed_ = true; sv.restore(); return; }
    // 2. bloom: bright pass (quarter res) + separable blur
    if (bloom) {
        glUseProgram(prog_bright_);
        glUniform1i(u_bright_[0], 0); glUniform1f(u_bright_[1], p.bloom_threshold);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo_[0]); glViewport(0, 0, bw_, bh_);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glUseProgram(prog_blur_);
        glUniform1i(u_blur_[0], 0);
        for (int pass = 0; pass < 2; ++pass) {   // two rounds of horizontal + vertical
            glBindFramebuffer(GL_FRAMEBUFFER, fbo_[1]); glBindTexture(GL_TEXTURE_2D, tex_[0]);
            glUniform2f(u_blur_[1], 1.0f / float(bw_), 0.0f);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            glBindFramebuffer(GL_FRAMEBUFFER, fbo_[0]); glBindTexture(GL_TEXTURE_2D, tex_[1]);
            glUniform2f(u_blur_[1], 0.0f, 1.0f / float(bh_));
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
    }
    // 3. composite back into the game framebuffer
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, GLuint(sv.fbd));
    glViewport(0, 0, w, h);
    glUseProgram(prog_main_);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, scene_);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, bloom ? tex_[0] : scene_);
    glUniform1i(u_main_[0], 0); glUniform1i(u_main_[1], 1);
    glUniform4f(u_main_[2], p.lift, p.night, p.saturation, p.contrast);
    glUniform4f(u_main_[3], p.temperature, p.tint, bloom ? p.bloom : 0.0f, p.tint_strength);
    glUniform3f(u_main_[4], p.tint_color.r, p.tint_color.g, p.tint_color.b);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    sv.restore();
    if (glGetError() != GL_NO_ERROR) { static bool logged = false; if (!logged) { logged = true; LOGE("postfx: GL error during the pass"); } }
}

}  // namespace esp

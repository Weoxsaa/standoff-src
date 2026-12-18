
// ================================================================================
// Do not re-upload without credits:
// Bot: @imguisource_bot
// ImGui Source: @ImGui_Source_FIXNEY
// shit src 🧨: @il2cpp_src
// ================================================================================

// Full-screen post pass on the finished game frame (default framebuffer), drawn BEFORE the ImGui overlay so that the menu and the ESP stay untouched.
// Copies the frame into a texture (glCopyTexSubImage2D), optionally builds a blurred bright-pass (bloom, quarter resolution) and writes the colour-graded
// result back. Every GL state it touches is restored. The game's own HUD is part of the frame and is graded together with the world.
#pragma once
#include <GLES3/gl3.h>

#include "world_fx.h"

namespace esp {

class PostFx {
public:
    void apply(int w, int h, const WorldFx& fx);   // no-op when no screen effect is enabled or after an unrecoverable GL error
    void drop_gl();                                // the GL context was lost / recreated: forget the object names
    bool failed() const { return failed_; }
private:
    bool ensure(int w, int h, bool bloom);
    GLuint compile(const char* vs, const char* fs);
    GLuint prog_main_ = 0, prog_bright_ = 0, prog_blur_ = 0, scene_ = 0, tex_[2] = {0, 0}, fbo_[2] = {0, 0};
    GLint u_main_[8] = {}, u_bright_[2] = {}, u_blur_[2] = {};
    int w_ = 0, h_ = 0, bw_ = 0, bh_ = 0;
    bool failed_ = false;
};

}  // namespace esp

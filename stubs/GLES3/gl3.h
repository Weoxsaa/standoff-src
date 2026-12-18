
// ================================================================================
// Source code from @imguisource_bot
// Primary: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Secondary: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#pragma once
using GLuint = unsigned int;
using GLint = int;
using GLenum = unsigned int;
inline constexpr GLenum GL_TEXTURE_BINDING_2D=1, GL_UNPACK_ALIGNMENT=2, GL_TEXTURE_2D=3, GL_TEXTURE_MIN_FILTER=4, GL_TEXTURE_MAG_FILTER=5, GL_LINEAR=6, GL_TEXTURE_WRAP_S=7, GL_TEXTURE_WRAP_T=8, GL_CLAMP_TO_EDGE=9, GL_RGBA=10, GL_UNSIGNED_BYTE=11;
inline void glGetIntegerv(GLenum, GLint* v) { *v = 0; }
inline void glGenTextures(int n, GLuint* ids) { static GLuint next=1; while(n--) *ids++=next++; }
inline void glDeleteTextures(int, const GLuint*) {}
inline void glBindTexture(GLenum, GLuint) {}
inline void glTexParameteri(GLenum, GLenum, GLint) {}
inline void glPixelStorei(GLenum, GLint) {}
inline void glTexImage2D(GLenum, GLint, GLint, GLint, GLint, GLint, GLenum, GLenum, const void*) {}

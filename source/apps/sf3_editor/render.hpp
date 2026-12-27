#pragma once

#include "glad.h"

#include <cmath>
#include <cstddef>
#include <vector>

#include "mapa.hpp"
#include "registro.hpp"

namespace editor {

inline const char* kVsVram = R"(#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec2 aUv;
layout(location=2) in vec4 aCol;
layout(location=3) in uvec2 aTex;
uniform mat4 uMvp;
uniform vec3 uEye;
out vec2 vUv;
out vec3 vCol;
out float vDist;
flat out uvec2 vTex;
flat out uint vBank;
void main() {
  gl_Position = uMvp * vec4(aPos, 1.0);
  vUv = aUv;
  vCol = aCol.rgb;
  vBank = uint(aCol.a * 255.0 + 0.5);
  vTex = aTex;
  vDist = length(aPos - uEye);
}
)";

inline const char* kFsVram = R"(#version 330 core
in vec2 vUv;
in vec3 vCol;
in float vDist;
flat in uvec2 vTex;
flat in uint vBank;
uniform usampler2D uVram0;
uniform usampler2D uVram1;
uniform int uModo;
uniform vec3 uResalte;
uniform vec2 uFog;
out vec4 oCol;
uint rd(int x, int y) {
  ivec2 p = ivec2(x & 1023, y & 511);
  return vBank == 1u ? texelFetch(uVram1, p, 0).r : texelFetch(uVram0, p, 0).r;
}
void main() {
  if (uModo == 2) { oCol = vec4(uResalte, 0.0); return; }
  uint tp = vTex.x, cl = vTex.y;
  int px = int(tp & 15u) * 64, py = int((tp >> 4) & 1u) * 256;
  int depth = int((tp >> 7) & 3u);
  int u = int(floor(vUv.x)) & 255, v = int(floor(vUv.y)) & 255;
  int cx = int(cl & 63u) * 16, cy = int((cl >> 6) & 511u);
  uint c;
  if (depth == 0) {
    uint w = rd(px + u / 4, py + v);
    c = rd(cx + int((w >> uint((u & 3) * 4)) & 15u), cy);
  } else if (depth == 1) {
    uint w = rd(px + u / 2, py + v);
    c = rd(cx + int((w >> uint((u & 1) * 8)) & 255u), cy);
  } else {
    c = rd(px + u, py + v);
  }
  if (uModo == 3) { oCol = vec4(vCol * (255.0 / 128.0) * 0.5, 1.0); return; }
  if (c == 0u) discard;
  vec3 t = vec3(float(c & 31u), float((c >> 5) & 31u), float((c >> 10) & 31u)) / 31.0;
  vec3 col = min(t * vCol * (255.0 / 128.0), vec3(1.0));
  if (uFog.y > uFog.x) col *= clamp((uFog.y - vDist) / (uFog.y - uFog.x), 0.0, 1.0);
  bool stp = (c & 0x8000u) != 0u;
  // Mezcla unica (ONE, ONE_MINUS_SRC_ALPHA): opaco a=1; 0: 0.5F+0.5B; 1: F+B; 3: 0.25F+B.
  if (uModo == 0 || !stp) { oCol = vec4(col, 1.0); return; }
  int mode = int((tp >> 5) & 3u);
  if (mode == 1) oCol = vec4(col, 0.0);
  else if (mode == 3) oCol = vec4(col * 0.25, 0.0);
  else oCol = vec4(col * 0.5, 0.5);
}
)";

inline const char* kVsLiso = R"(#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec4 aCol;
uniform mat4 uMvp;
out vec4 vCol;
void main() { gl_Position = uMvp * vec4(aPos, 1.0); vCol = aCol; }
)";
inline const char* kFsLiso = R"(#version 330 core
in vec4 vCol;
out vec4 oCol;
void main() { oCol = vec4(vCol.rgb * vCol.a, vCol.a); }
)";

struct VLiso {
  float x, y, z;
  std::uint8_t r, g, b, a;
};

inline GLuint compilar(GLenum tipo, const char* src) {
  GLuint s = glCreateShader(tipo);
  glShaderSource(s, 1, &src, nullptr);
  glCompileShader(s);
  GLint ok = 0;
  glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) { char b[2048]; glGetShaderInfoLog(s, sizeof b, nullptr, b); logf("shader: %s\n", b); }
  return s;
}
inline GLuint programa(const char* vs, const char* fs) {
  GLuint p = glCreateProgram();
  glAttachShader(p, compilar(GL_VERTEX_SHADER, vs));
  glAttachShader(p, compilar(GL_FRAGMENT_SHADER, fs));
  glLinkProgram(p);
  GLint ok = 0;
  glGetProgramiv(p, GL_LINK_STATUS, &ok);
  if (!ok) { char b[2048]; glGetProgramInfoLog(p, sizeof b, nullptr, b); logf("programa: %s\n", b); }
  return p;
}

struct Gpu {
  GLuint progVram = 0, progLiso = 0;
  GLuint vao[2]{}, vbo[2]{}, tex[2]{};
  GLuint vaoLiso = 0, vboLiso = 0;
  GLint uMvp = -1, uEye = -1, uModo = -1, uResalte = -1, uFog = -1, uMvpLiso = -1;

  void iniciar() {
    progVram = programa(kVsVram, kFsVram);
    progLiso = programa(kVsLiso, kFsLiso);
    uMvp = glGetUniformLocation(progVram, "uMvp");
    uEye = glGetUniformLocation(progVram, "uEye");
    uModo = glGetUniformLocation(progVram, "uModo");
    uResalte = glGetUniformLocation(progVram, "uResalte");
    uFog = glGetUniformLocation(progVram, "uFog");
    uMvpLiso = glGetUniformLocation(progLiso, "uMvp");
    glUseProgram(progVram);
    glUniform1i(glGetUniformLocation(progVram, "uVram0"), 0);
    glUniform1i(glGetUniformLocation(progVram, "uVram1"), 1);
    glGenVertexArrays(2, vao);
    glGenBuffers(2, vbo);
    glGenTextures(2, tex);
    for (int i = 0; i < 2; ++i) {
      glBindVertexArray(vao[i]);
      glBindBuffer(GL_ARRAY_BUFFER, vbo[i]);
      glEnableVertexAttribArray(0);
      glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)offsetof(Vert, x));
      glEnableVertexAttribArray(1);
      glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)offsetof(Vert, u));
      glEnableVertexAttribArray(2);
      glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vert), (void*)offsetof(Vert, r));
      glEnableVertexAttribArray(3);
      glVertexAttribIPointer(3, 2, GL_UNSIGNED_SHORT, sizeof(Vert), (void*)offsetof(Vert, tpage));
      glBindTexture(GL_TEXTURE_2D, tex[i]);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }
    glGenVertexArrays(1, &vaoLiso);
    glGenBuffers(1, &vboLiso);
    glBindVertexArray(vaoLiso);
    glBindBuffer(GL_ARRAY_BUFFER, vboLiso);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(VLiso), (void*)offsetof(VLiso, x));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(VLiso), (void*)offsetof(VLiso, r));
    glBindVertexArray(0);
  }

  void subirMapa(const Mapa& m) {
    const std::vector<Vert>* listas[2] = {&m.opaco, &m.semi};
    for (int i = 0; i < 2; ++i) {
      glBindBuffer(GL_ARRAY_BUFFER, vbo[i]);
      glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(listas[i]->size() * sizeof(Vert)), listas[i]->data(), GL_STATIC_DRAW);
      glBindTexture(GL_TEXTURE_2D, tex[i]);
      glPixelStorei(GL_UNPACK_ALIGNMENT, 2);
      glTexImage2D(GL_TEXTURE_2D, 0, GL_R16UI, 1024, 512, 0, GL_RED_INTEGER, GL_UNSIGNED_SHORT, m.vram[i].data());
    }
  }

  void liso(const std::vector<VLiso>& v, GLenum modo, const float mvp[16]) {
    if (v.empty()) return;
    glUseProgram(progLiso);
    glUniformMatrix4fv(uMvpLiso, 1, GL_FALSE, mvp);
    glBindVertexArray(vaoLiso);
    glBindBuffer(GL_ARRAY_BUFFER, vboLiso);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(v.size() * sizeof(VLiso)), v.data(), GL_STREAM_DRAW);
    glDrawArrays(modo, 0, GLsizei(v.size()));
  }
};

inline void cajaLineas(std::vector<VLiso>& out, const float* c, std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) {
  const float x[2] = {c[0], c[3]}, y[2] = {c[1], c[4]}, z[2] = {c[2], c[5]};
  auto P = [&](int i, int j, int k) { return VLiso{x[i], y[j], z[k], r, g, b, a}; };
  for (int j = 0; j < 2; ++j)
    for (int k = 0; k < 2; ++k) { out.push_back(P(0, j, k)); out.push_back(P(1, j, k)); }
  for (int i = 0; i < 2; ++i)
    for (int k = 0; k < 2; ++k) { out.push_back(P(i, 0, k)); out.push_back(P(i, 1, k)); }
  for (int i = 0; i < 2; ++i)
    for (int j = 0; j < 2; ++j) { out.push_back(P(i, j, 0)); out.push_back(P(i, j, 1)); }
}

}

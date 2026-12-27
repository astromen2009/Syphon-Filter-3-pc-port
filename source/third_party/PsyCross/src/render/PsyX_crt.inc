#if defined(RENDERER_OGL)
// filtro CRT. Es el ultimo paso de la imagen: el cuadro terminado (mundo, HUD, menus y videos) se
// lleva a la ventana con un sombreador en vez de con la copia normal. g_cfg_crt: 0 no, 1 lineas (monitor), 2 televisor (curvado).
int g_cfg_crt = 0;
static const char *kCrtShader = R"CRT(
#ifdef VERTEX
varying vec2 v_uv;
void main() {
  vec2 p = gl_VertexID == 0 ? vec2(0.0, 0.0) : gl_VertexID == 1 ? vec2(2.0, 0.0) : vec2(0.0, 2.0);
  v_uv = p;
  gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
#else
varying vec2 v_uv;
uniform sampler2D u_tex;
uniform vec4 u_src;    // rectangulo de la imagen dentro de la textura
uniform vec4 u_out;    // ancho, alto en pixeles; lineas; televisor (1) o no (0)
vec3 lin(vec2 uv) { vec3 c = texture2D(u_tex, u_src.xy + clamp(uv, vec2(0.0005), vec2(0.9995)) * u_src.zw).rgb; return c * c; }
void main() {
  vec2 uv = v_uv;
  float tele = u_out.w, borde = 1.0;
  if (tele > 0.5) {
    vec2 p = uv * 2.0 - 1.0;
    p *= 1.0 + vec2(0.018, 0.030) * p.yx * p.yx;          // tubo ligeramente abombado
    uv = p * 0.5 + 0.5;
    vec2 q = (abs(p) - 1.0) * u_out.xy * 0.5 + 0.030 * u_out.y;   // esquinas redondeadas (en pixeles)
    float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - 0.030 * u_out.y;
    borde = clamp(0.5 - d * 0.6, 0.0, 1.0);
    if (borde <= 0.0) { fragColor = vec4(0.0, 0.0, 0.0, 1.0); return; }
    borde *= 1.0 - 0.16 * dot(p, p) * 0.5;                  // un poco mas oscuro hacia las esquinas
  }
  vec2 px = 1.0 / u_out.xy;
  float h = (tele > 0.5 ? 0.85 : 0.45) * u_out.y / 720.0;     // el haz reparte la luz a los lados
  vec3 c = lin(uv) * 0.50 + (lin(uv + vec2(h * px.x, 0.0)) + lin(uv - vec2(h * px.x, 0.0))) * 0.25;
  float g = 3.6 * u_out.y / 720.0;                             // brillo que se derrama (halo)
  vec3 halo = (lin(uv + vec2(g, g) * px) + lin(uv + vec2(-g, g) * px) + lin(uv + vec2(g, -g) * px) + lin(uv - vec2(g, g) * px)
             + lin(uv + vec2(2.0 * g, 0.0) * px) + lin(uv - vec2(2.0 * g, 0.0) * px)) / 6.0;
  c = mix(c, max(c, halo), tele > 0.5 ? 0.22 : 0.12);
  // lineas del haz: la luz fuerte las ensancha (se notan menos en lo claro, como en un tubo de verdad)
  float l = clamp(max(c.r, max(c.g, c.b)), 0.0, 1.0);
  float fuerza = (tele > 0.5 ? 0.62 : 0.46) * (1.0 - 0.55 * sqrt(l)) * smoothstep(1.5, 3.0, u_out.y / u_out.z);
  float onda = 0.5 + 0.5 * cos(6.2831853 * uv.y * u_out.z);
  c *= (1.0 - fuerza * onda) / (1.0 - 0.42 * fuerza);
  if (tele > 0.5) {                                             // rejilla de fosforo: columnas roja, verde y azul
    float col = mod(floor(gl_FragCoord.x), 3.0);
    vec3 m = col < 0.5 ? vec3(1.0, 0.80, 0.80) : col < 1.5 ? vec3(0.80, 1.0, 0.80) : vec3(0.80, 0.80, 1.0);
    c *= m * 1.13;
  }
  fragColor = vec4(sqrt(clamp(c, 0.0, 1.0)) * borde, 1.0);
}
#endif
)CRT";
// Devuelve 1 si presento el cuadro (0: sin filtro o sin sombreador: copia normal).
static int PsyX_PresentCRT(const PsyXPresentationViewport &dst, const PsyXPresentationViewport &src) {
  static GLuint prog = 0, vao = 0; static GLint uTex = -1, uSrc = -1, uOut = -1; static bool tried = false;
  if (g_cfg_crt <= 0 || dst.w <= 0 || dst.h <= 0) return 0;
  if (!tried) {
    tried = true;
    prog = GR_Shader_Compile(kCrtShader, 0);
    GLint ok = GL_FALSE; if (prog) glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (ok != GL_TRUE) { eprintwarn("CRT filter unavailable\n"); prog = 0; }
    else { uTex = glGetUniformLocation(prog, "u_tex"); uSrc = glGetUniformLocation(prog, "u_src"); uOut = glGetUniformLocation(prog, "u_out"); glGenVertexArrays(1, &vao); }
  }
  if (!prog) return 0;
  const GLboolean blend = glIsEnabled(GL_BLEND), depth = glIsEnabled(GL_DEPTH_TEST), stencil = glIsEnabled(GL_STENCIL_TEST), srgb = glIsEnabled(GL_FRAMEBUFFER_SRGB);
  GLint vp[4] = {}, pr = 0, va = 0, act = 0, tex0 = 0; GLboolean dm = GL_TRUE, cm[4];
  glGetIntegerv(GL_VIEWPORT, vp); glGetIntegerv(GL_CURRENT_PROGRAM, &pr); glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &va); glGetIntegerv(GL_ACTIVE_TEXTURE, &act);
  glGetBooleanv(GL_DEPTH_WRITEMASK, &dm); glGetBooleanv(GL_COLOR_WRITEMASK, cm);
  glActiveTexture(GL_TEXTURE0); glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex0);
  glDisable(GL_BLEND); glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE); glDisable(GL_STENCIL_TEST); glDisable(GL_FRAMEBUFFER_SRGB);
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glViewport(dst.x, dst.y, dst.w, dst.h);
  glBindTexture(GL_TEXTURE_2D, g_glNativeColorTexture);
  GLint mag = GL_NEAREST, mn = GL_NEAREST; glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, &mag); glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, &mn);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glUseProgram(prog); glBindVertexArray(vao);
  const float W = float(g_nativeFramebufferWidth), H = float(g_nativeFramebufferHeight);
  // cada linea del haz ocupa un numero entero de pixeles (~240 lineas como la PS1): asi no salen bandas
  const float paso = float(dst.h < 480 ? 2 : (dst.h + 120) / 240);
  glUniform1i(uTex, 0); glUniform4f(uSrc, src.x / W, src.y / H, src.w / W, src.h / H);
  glUniform4f(uOut, float(dst.w), float(dst.h), float(dst.h) / paso, g_cfg_crt >= 2 ? 1.0f : 0.0f);
  glDrawArrays(GL_TRIANGLES, 0, 3);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, mag); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mn);
  glBindTexture(GL_TEXTURE_2D, GLuint(tex0)); glActiveTexture(GLenum(act)); glBindVertexArray(GLuint(va)); glUseProgram(GLuint(pr));
  glViewport(vp[0], vp[1], vp[2], vp[3]); glColorMask(cm[0], cm[1], cm[2], cm[3]); glDepthMask(dm);
  if (blend) glEnable(GL_BLEND); if (depth) glEnable(GL_DEPTH_TEST); if (stencil) glEnable(GL_STENCIL_TEST); if (srgb) glEnable(GL_FRAMEBUFFER_SRGB);
  return 1;
}

// imagen (video, fondo del titulo) ampliada con calidad: bicubica (Catmull-Rom en 9 lecturas) sin rebordes (se limita a los
// cuatro texels vecinos) y con un grano de menos de un nivel de 8 bits para que los degradados no salgan a bandas. El rectangulo va
// en fracciones de la imagen (0..1, y hacia abajo); fuera de el no se dibuja. Devuelve 0 si no hay sombreador.
static const char *kImageShader = R"IMG(
#ifdef VERTEX
varying vec2 v_uv;
uniform vec4 u_rect;
void main() {
  vec2 p = vec2((gl_VertexID == 1 || gl_VertexID == 3) ? 1.0 : 0.0, gl_VertexID >= 2 ? 1.0 : 0.0);
  v_uv = p;
  vec2 q = mix(u_rect.xy, u_rect.zw, p);
  gl_Position = vec4(q.x * 2.0 - 1.0, 1.0 - q.y * 2.0, 0.0, 1.0);
}
#else
varying vec2 v_uv;
uniform sampler2D u_tex;
uniform vec2 u_size;
vec3 T(vec2 p) { return texture2D(u_tex, clamp(p, vec2(0.5), u_size - 0.5) / u_size).rgb; }
void main() {
  vec2 pos = v_uv * u_size, c = floor(pos - 0.5) + 0.5, f = pos - c;
  vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f)), w1 = 1.0 + f * f * (-2.5 + 1.5 * f), w2 = f * (0.5 + f * (2.0 - 1.5 * f)), w3 = f * f * (-0.5 + 0.5 * f);
  vec2 w12 = w1 + w2, p0 = c - 1.0, p3 = c + 2.0, p12 = c + w2 / w12;
  vec3 s = (T(vec2(p0.x, p0.y)) * w0.x + T(vec2(p12.x, p0.y)) * w12.x + T(vec2(p3.x, p0.y)) * w3.x) * w0.y
         + (T(vec2(p0.x, p12.y)) * w0.x + T(vec2(p12.x, p12.y)) * w12.x + T(vec2(p3.x, p12.y)) * w3.x) * w12.y
         + (T(vec2(p0.x, p3.y)) * w0.x + T(vec2(p12.x, p3.y)) * w12.x + T(vec2(p3.x, p3.y)) * w3.x) * w3.y;
  vec3 a = T(c), b = T(c + vec2(1.0, 0.0)), d = T(c + vec2(0.0, 1.0)), e = T(c + vec2(1.0, 1.0));
  s = clamp(s, min(min(a, b), min(d, e)), max(max(a, b), max(d, e)));
  float n = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5;
  fragColor = vec4(s + n / 255.0, 1.0);
}
#endif
)IMG";
extern "C" int GR_DrawImageHQ(TextureID texture, int width, int height, float fx0, float fy0, float fx1, float fy1) {
  static GLuint prog = 0, vao = 0; static GLint uTex = -1, uRect = -1, uSize = -1; static bool tried = false;
  if (texture == 0 || width <= 0 || height <= 0) return 0;
  if (!tried) {
    tried = true;
    prog = GR_Shader_Compile(kImageShader, 0);
    GLint ok = GL_FALSE; if (prog) glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (ok != GL_TRUE) { eprintwarn("image shader unavailable\n"); prog = 0; }
    else { uTex = glGetUniformLocation(prog, "u_tex"); uRect = glGetUniformLocation(prog, "u_rect"); uSize = glGetUniformLocation(prog, "u_size"); glGenVertexArrays(1, &vao); }
  }
  if (!prog) return 0;
  const GLboolean blend = glIsEnabled(GL_BLEND), depth = glIsEnabled(GL_DEPTH_TEST), stencil = glIsEnabled(GL_STENCIL_TEST), scis = glIsEnabled(GL_SCISSOR_TEST);
  GLint vp[4] = {}, pr = 0, va = 0, act = 0, tex0 = 0; GLboolean dm = GL_TRUE;
  glGetIntegerv(GL_VIEWPORT, vp); glGetIntegerv(GL_CURRENT_PROGRAM, &pr); glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &va); glGetIntegerv(GL_ACTIVE_TEXTURE, &act);
  glGetBooleanv(GL_DEPTH_WRITEMASK, &dm);
  glActiveTexture(GL_TEXTURE0); glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex0);
  glDisable(GL_BLEND); glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE); glDisable(GL_STENCIL_TEST); glDisable(GL_SCISSOR_TEST);
  const PsyXPresentationViewport rv = PsyX_GetRenderViewport();
  glViewport(rv.x, rv.y, rv.w, rv.h);
  glBindTexture(GL_TEXTURE_2D, texture);
  GLint mag = GL_LINEAR, mn = GL_LINEAR; glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, &mag); glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, &mn);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glUseProgram(prog); glBindVertexArray(vao);
  glUniform1i(uTex, 0); glUniform4f(uRect, fx0, fy0, fx1, fy1); glUniform2f(uSize, float(width), float(height));
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, mag); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mn);
  glBindTexture(GL_TEXTURE_2D, GLuint(tex0)); glActiveTexture(GLenum(act)); glBindVertexArray(GLuint(va)); glUseProgram(GLuint(pr));
  // La imagen se acaba de subir con glBindTexture directo: lo enlazado de verdad puede no ser lo que recuerda GR_SetTexture (y lo siguiente se
  // pintaba con la imagen: las opciones del titulo salian con trozos del fondo). A 0 = la proxima GR_SetTexture enlaza siempre.
  g_lastBoundTexture = 0;
  glViewport(vp[0], vp[1], vp[2], vp[3]); glDepthMask(dm);
  if (blend) glEnable(GL_BLEND); if (depth) glEnable(GL_DEPTH_TEST); if (stencil) glEnable(GL_STENCIL_TEST); if (scis) glEnable(GL_SCISSOR_TEST);
  return 1;
}
#else
int g_cfg_crt = 0;
extern "C" int GR_DrawImageHQ(TextureID, int, int, float, float, float, float) { return 0; }
#endif

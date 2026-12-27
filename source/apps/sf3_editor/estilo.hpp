#pragma once

#include "imgui.h"
#include "imgui_internal.h"
#include "glad.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>

namespace editor::estilo {

inline const ImVec4 kElegido = ImVec4(150 / 255.f, 178 / 255.f, 255 / 255.f, 1.f);
inline const ImVec4 kApagado = ImVec4(92 / 255.f, 106 / 255.f, 166 / 255.f, 1.f);
inline const ImVec4 kMuyApagado = ImVec4(60 / 255.f, 68 / 255.f, 110 / 255.f, 1.f);
inline const ImU32 kResalte = IM_COL32(40, 50, 90, 255);
inline const ImU32 kResalteSuave = IM_COL32(20, 25, 45, 255);

inline ImFont* g_letraNormal = nullptr;
inline ImFont* g_letraTitulo = nullptr;
inline ImFont* g_letraMono = nullptr;

inline void cbSuma(const ImDrawList*, const ImDrawCmd*) { glBlendFuncSeparate(GL_ONE, GL_ONE, GL_ONE, GL_ONE); }

inline void resalte(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col = kResalte) {
  dl->AddCallback(cbSuma, nullptr);
  dl->AddRectFilled(a, b, col);
  dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
}

struct Cursor {
  float a[4]{}, d[4]{};
  double t = -10, visto = -10;
};
inline std::map<ImGuiID, Cursor>& cursores() {
  static std::map<ImGuiID, Cursor> c;
  return c;
}

inline void cursor(ImDrawList* dl, ImGuiID zona, ImVec2 origen, float x0, float y0, float x1, float y1) {
  auto& c = cursores()[zona];
  const double now = ImGui::GetTime();
  const float n[4] = {x0, y0, x1, y1};
  auto ahora = [&](float* r) {
    float k = std::clamp(float(now - c.t) / 0.13f, 0.0f, 1.0f);
    k = 1.0f - (1.0f - k) * (1.0f - k) * (1.0f - k);
    for (int i = 0; i < 4; ++i) r[i] = c.a[i] + (c.d[i] - c.a[i]) * k;
  };
  if (now - c.visto > 0.2) {
    const float xm = (x0 + x1) * 0.5f;
    c.a[0] = xm; c.a[1] = y0; c.a[2] = xm; c.a[3] = y1;
    for (int i = 0; i < 4; ++i) c.d[i] = n[i];
    c.t = now;
  } else if (std::abs(c.d[0] - n[0]) + std::abs(c.d[1] - n[1]) + std::abs(c.d[2] - n[2]) + std::abs(c.d[3] - n[3]) > 0.01f) {
    float r[4]; ahora(r);
    for (int i = 0; i < 4; ++i) { c.a[i] = r[i]; c.d[i] = n[i]; }
    c.t = now;
  }
  c.visto = now;
  float r[4]; ahora(r);
  if (r[2] - r[0] < 1.0f) return;
  resalte(dl, ImVec2(origen.x + r[0], origen.y + r[1]), ImVec2(origen.x + r[2], origen.y + r[3]));
}

inline bool opcion(const char* etiqueta, bool elegida, ImGuiID zona, const ImVec4* icono = nullptr, const char* derecha = nullptr,
                   bool* dobleClic = nullptr) {
  ImGuiWindow* w = ImGui::GetCurrentWindow();
  if (w->SkipItems) return false;
  ImGui::PushID(etiqueta);
  const ImVec2 p = ImGui::GetCursorScreenPos();
  const float alto = ImGui::GetTextLineHeight() + 6.0f;
  const float ancho = ImGui::GetContentRegionAvail().x;
  ImGui::InvisibleButton("##op", ImVec2(std::max(ancho, 1.0f), alto));
  const bool pulsada = ImGui::IsItemClicked(ImGuiMouseButton_Left);
  if (dobleClic) *dobleClic = ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
  const bool encima = ImGui::IsItemHovered();
  ImDrawList* dl = ImGui::GetWindowDrawList();

  const ImVec2 origen(w->DC.CursorStartPos.x, w->DC.CursorStartPos.y);
  if (elegida) cursor(dl, zona, origen, p.x - origen.x, p.y - origen.y, p.x + ancho - origen.x, p.y + alto - origen.y);
  else if (encima) resalte(dl, p, ImVec2(p.x + ancho, p.y + alto), kResalteSuave);
  float x = p.x + 6.0f;
  if (icono) {
    const float s = 7.0f, cy = p.y + alto * 0.5f;
    dl->AddRectFilled(ImVec2(x, cy - s * 0.5f), ImVec2(x + s, cy + s * 0.5f), ImGui::GetColorU32(*icono));
    x += s + 7.0f;
  }
  const ImU32 col = ImGui::GetColorU32(elegida || encima ? kElegido : kApagado);

  const ImVec2 ts = derecha ? ImGui::CalcTextSize(derecha) : ImVec2(0, 0);
  const float fin = p.x + ancho - 6.0f - (derecha ? ts.x + 10.0f : 0.0f);
  ImGui::PushStyleColor(ImGuiCol_Text, col);
  ImGui::RenderTextEllipsis(dl, ImVec2(x, p.y + 3.0f), ImVec2(fin, p.y + alto), fin, fin, etiqueta, ImGui::FindRenderedTextEnd(etiqueta), nullptr);
  ImGui::PopStyleColor();
  if (derecha) {
    dl->AddText(ImVec2(p.x + ancho - ts.x - 6.0f, p.y + 3.0f), ImGui::GetColorU32(elegida ? kApagado : kMuyApagado), derecha);
  }
  ImGui::PopID();
  return pulsada;
}

inline int conmutador(const char* const* etiquetas, int n, int actual, ImGuiID zona) {
  ImGuiWindow* w = ImGui::GetCurrentWindow();
  if (w->SkipItems) return actual;
  const ImVec2 p = ImGui::GetCursorScreenPos();
  const float ancho = std::max(ImGui::GetContentRegionAvail().x, 1.0f), alto = ImGui::GetFrameHeight() + 4.0f, parte = ancho / float(n);
  const ImVec2 origen(w->DC.CursorStartPos.x, w->DC.CursorStartPos.y);
  ImDrawList* dl = ImGui::GetWindowDrawList();
  dl->AddRectFilled(p, ImVec2(p.x + ancho, p.y + alto), ImGui::GetColorU32(ImGuiCol_FrameBg));
  int nueva = actual;
  for (int i = 0; i < n; ++i) {
    const ImVec2 a(p.x + parte * float(i), p.y), b(a.x + parte, p.y + alto);
    ImGui::SetCursorScreenPos(a);
    ImGui::PushID(i);
    if (ImGui::InvisibleButton(etiquetas[i], ImVec2(parte, alto))) nueva = i;
    const bool encima = ImGui::IsItemHovered();
    ImGui::PopID();
    if (i == actual) cursor(dl, zona, origen, a.x - origen.x, a.y - origen.y, b.x - origen.x, b.y - origen.y);
    else if (encima) resalte(dl, a, b, kResalteSuave);
    const ImVec2 ts = ImGui::CalcTextSize(etiquetas[i]);
    dl->AddText(ImVec2(a.x + (parte - ts.x) * 0.5f, a.y + (alto - ts.y) * 0.5f), ImGui::GetColorU32(i == actual || encima ? kElegido : kApagado), etiquetas[i]);
  }
  return nueva;
}

inline void titulo(const char* t) {
  if (g_letraTitulo) ImGui::PushFont(g_letraTitulo);
  ImGui::TextColored(kElegido, "%s", t);
  if (g_letraTitulo) ImGui::PopFont();
}

inline void dato(const char* etiqueta, const char* fmt, ...) IM_FMTARGS(2);
inline void dato(const char* etiqueta, const char* fmt, ...) {

  const float col = std::max(std::min(ImGui::GetFontSize() * 9.0f, ImGui::GetContentRegionAvail().x * 0.40f),
                             ImGui::CalcTextSize(etiqueta).x + ImGui::GetFontSize() * 0.8f);
  ImGui::TextColored(kApagado, "%s", etiqueta);
  ImGui::SameLine(col);
  va_list a;
  va_start(a, fmt);
  ImGui::PushStyleColor(ImGuiCol_Text, kElegido);
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextWrappedV(fmt, a);
  ImGui::PopTextWrapPos();
  ImGui::PopStyleColor();
  va_end(a);
}

inline void aplicar() {
  ImGuiStyle& s = ImGui::GetStyle();
  s.WindowRounding = 0; s.ChildRounding = 0; s.FrameRounding = 0; s.PopupRounding = 0; s.ScrollbarRounding = 0;
  s.GrabRounding = 0; s.TabRounding = 0;
  s.WindowBorderSize = 1; s.FrameBorderSize = 0; s.PopupBorderSize = 1; s.ChildBorderSize = 0;
  s.WindowPadding = ImVec2(10, 10); s.FramePadding = ImVec2(8, 4); s.ItemSpacing = ImVec2(8, 5);
  s.ScrollbarSize = 11; s.GrabMinSize = 10; s.WindowTitleAlign = ImVec2(0.0f, 0.5f);
  ImVec4* c = s.Colors;
  auto rgb = [](int r, int g, int b, float a = 1.f) { return ImVec4(r / 255.f, g / 255.f, b / 255.f, a); };
  c[ImGuiCol_Text] = rgb(150, 178, 255);
  c[ImGuiCol_TextDisabled] = rgb(60, 68, 110);
  c[ImGuiCol_WindowBg] = rgb(8, 9, 22, 0.94f);
  c[ImGuiCol_ChildBg] = rgb(0, 0, 0, 0);
  c[ImGuiCol_PopupBg] = rgb(10, 11, 26, 0.97f);
  c[ImGuiCol_Border] = rgb(40, 50, 90, 0.9f);
  c[ImGuiCol_BorderShadow] = rgb(0, 0, 0, 0);
  c[ImGuiCol_FrameBg] = rgb(18, 21, 42);
  c[ImGuiCol_FrameBgHovered] = rgb(30, 36, 68);
  c[ImGuiCol_FrameBgActive] = rgb(40, 50, 90);
  c[ImGuiCol_TitleBg] = rgb(12, 14, 32);
  c[ImGuiCol_TitleBgActive] = rgb(18, 22, 48);
  c[ImGuiCol_TitleBgCollapsed] = rgb(12, 14, 32);
  c[ImGuiCol_MenuBarBg] = rgb(10, 11, 26);
  c[ImGuiCol_ScrollbarBg] = rgb(0, 0, 0, 0);
  c[ImGuiCol_ScrollbarGrab] = rgb(40, 50, 90);
  c[ImGuiCol_ScrollbarGrabHovered] = rgb(56, 70, 126);
  c[ImGuiCol_ScrollbarGrabActive] = rgb(70, 88, 158);
  c[ImGuiCol_CheckMark] = rgb(150, 178, 255);
  c[ImGuiCol_SliderGrab] = rgb(92, 106, 166);
  c[ImGuiCol_SliderGrabActive] = rgb(150, 178, 255);
  c[ImGuiCol_Button] = rgb(26, 32, 60);
  c[ImGuiCol_ButtonHovered] = rgb(40, 50, 90);
  c[ImGuiCol_ButtonActive] = rgb(56, 70, 126);
  c[ImGuiCol_Header] = rgb(40, 50, 90);
  c[ImGuiCol_HeaderHovered] = rgb(30, 37, 68);
  c[ImGuiCol_HeaderActive] = rgb(48, 60, 108);
  c[ImGuiCol_Separator] = rgb(30, 36, 68);
  c[ImGuiCol_SeparatorHovered] = rgb(56, 70, 126);
  c[ImGuiCol_SeparatorActive] = rgb(92, 106, 166);
  c[ImGuiCol_ResizeGrip] = rgb(0, 0, 0, 0);
  c[ImGuiCol_ResizeGripHovered] = rgb(40, 50, 90);
  c[ImGuiCol_ResizeGripActive] = rgb(56, 70, 126);
  c[ImGuiCol_Tab] = rgb(14, 16, 36);
  c[ImGuiCol_TabHovered] = rgb(40, 50, 90);
  c[ImGuiCol_TabSelected] = rgb(30, 37, 70);
  c[ImGuiCol_TabSelectedOverline] = rgb(0, 0, 0, 0);
  c[ImGuiCol_TabDimmed] = rgb(14, 16, 36);
  c[ImGuiCol_TabDimmedSelected] = rgb(24, 29, 56);
  c[ImGuiCol_TableHeaderBg] = rgb(16, 19, 40);
  c[ImGuiCol_TableBorderStrong] = rgb(30, 36, 68);
  c[ImGuiCol_TableBorderLight] = rgb(22, 26, 50);
  c[ImGuiCol_TableRowBg] = rgb(0, 0, 0, 0);
  c[ImGuiCol_TableRowBgAlt] = rgb(255, 255, 255, 0.02f);
  c[ImGuiCol_TextSelectedBg] = rgb(40, 50, 90);
  c[ImGuiCol_NavHighlight] = rgb(92, 106, 166);
  c[ImGuiCol_ModalWindowDimBg] = rgb(0, 0, 0, 0.5f);
}

inline void cargarLetras(float escala) {
  ImGuiIO& io = ImGui::GetIO();
  ImFontConfig cfg;
  cfg.OversampleH = 2; cfg.OversampleV = 2;
  const ImWchar* rangos = io.Fonts->GetGlyphRangesDefault();
  auto existe = [](const char* p) { if (FILE* f = std::fopen(p, "rb")) { std::fclose(f); return true; } return false; };
  const char* normal = "C:\\Windows\\Fonts\\segoeui.ttf";
  const char* negrita = "C:\\Windows\\Fonts\\segoeuib.ttf";
  const char* mono = "C:\\Windows\\Fonts\\consola.ttf";
  if (existe(normal)) g_letraNormal = io.Fonts->AddFontFromFileTTF(normal, 16.0f * escala, &cfg, rangos);
  if (!g_letraNormal) g_letraNormal = io.Fonts->AddFontDefault();
  if (existe(negrita)) g_letraTitulo = io.Fonts->AddFontFromFileTTF(negrita, 17.0f * escala, &cfg, rangos);
  if (existe(mono)) g_letraMono = io.Fonts->AddFontFromFileTTF(mono, 14.0f * escala, &cfg, rangos);
  if (!g_letraTitulo) g_letraTitulo = g_letraNormal;
  if (!g_letraMono) g_letraMono = g_letraNormal;
  io.FontDefault = g_letraNormal;
}

inline void crecer(ImVec2 centro, ImVec2 tam, double abierta) {
  float k = std::clamp(float(ImGui::GetTime() - abierta) / 0.15f, 0.0f, 1.0f);
  k = 1.0f - (1.0f - k) * (1.0f - k) * (1.0f - k);
  const float s = 0.8f + 0.2f * k;
  ImGui::SetNextWindowSize(ImVec2(tam.x * s, tam.y * s), ImGuiCond_Always);
  ImGui::SetNextWindowPos(centro, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
  ImGui::SetNextWindowBgAlpha(0.94f * k + 0.3f * (1 - k));
}

}

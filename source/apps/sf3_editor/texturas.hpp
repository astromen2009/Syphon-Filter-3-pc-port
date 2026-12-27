#pragma once

#include "mapa.hpp"

#include <numeric>
#include <set>

namespace editor {

struct Imagen {
  int pag = 0, fila = 0;
  int u = 0, v = 0, w = 0, h = 0;
  int orient = 0;
  double mw = 0, mh = 0;
  std::uint32_t material = 0;
  int usos = 0;
  bool agujeros = false;
  bool puerta = false;
  std::string modelo;
  int ancho() const { return orient & 1 ? h : w; }
  int alto() const { return orient & 1 ? w : h; }
};

inline void aPagina(int orient, double s, double t, double& p, double& q) {
  p = s; q = t;
  if (orient & 1) std::swap(p, q);
  if (orient & 2) p = 1 - p;
  if (orient & 4) q = 1 - q;
}

inline int orientar(int orient, bool girar) {
  for (int o = 0; o < 8; ++o) {
    bool igual = true;
    for (int k = 0; k < 4; ++k) {
      const double s = k & 1, t = k >> 1;
      double p, q, a, b;
      aPagina(o, s, t, p, q);
      if (girar) aPagina(orient, t, 1 - s, a, b); else aPagina(orient, 1 - s, t, a, b);
      igual = igual && p == a && q == b;
    }
    if (igual) return o;
  }
  return orient;
}

inline bool paginaComun(int s) { return s == 12 || s == 13 || s == 28 || s == 31; }

inline bool paginasFijas(const Mapa& m) {
  for (const auto& e : m.escenas)
    if (e && ((e->texturePageMask() & 0x003f003fu) || (e->texturePageMask() & ~m.mascaraVlf))) return false;
  return true;
}

inline std::optional<int> paginaEnSala(const Mapa& m, std::size_t sala, int s) {
  if (sala >= m.escenas.size() || !m.escenas[sala] || s < 0 || s > 31) return {};
  const int x = s & 15;
  if (x >= 12) return paginaComun(s) || (m.mascaraVlf >> s & 1) ? std::optional<int>(s) : std::nullopt;
  const std::uint32_t mascara = m.escenas[sala]->texturePageMask();
  if (!(mascara >> s & 1) && !((m.mascaraVlf >> s & 1) && paginasFijas(m))) return {};
  const int cruda = x < 6 ? s + 6 : s;
  const auto r = sf::assets::resolveEmdTexturePageSource(std::uint16_t(cruda), mascara, m.mascaraVlf);
  return r && int(*r) == s ? std::optional<int>(cruda) : std::nullopt;
}

namespace detalle {
struct CaraTex {
  int n = 3, pag = 0, fila = 0, uv[4][2]{};
  double v[4][3]{};
  std::uint32_t material = 0;
};
inline void cruz(const double a[3], const double b[3], double r[3]) { for (int k = 0; k < 3; ++k) r[k] = a[(k + 1) % 3] * b[(k + 2) % 3] - a[(k + 2) % 3] * b[(k + 1) % 3]; }
inline double punto(const double a[3], const double b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

inline void juntarDibujos(const std::vector<CaraTex>& cs, const std::string& modelo, bool puerta, std::vector<Imagen>& out) {
  std::vector<int> padre(cs.size());
  std::iota(padre.begin(), padre.end(), 0);
  std::function<int(int)> raiz = [&](int i) { while (padre[std::size_t(i)] != i) i = padre[std::size_t(i)] = padre[std::size_t(padre[std::size_t(i)])]; return i; };
  std::vector<std::array<double, 3>> normal(cs.size());
  using P = std::array<int, 3>;
  struct Lado { int cara; int uv[2][2]; };
  std::map<std::array<int, 8>, std::vector<Lado>> lados;
  for (std::size_t i = 0; i < cs.size(); ++i) {
    const auto& c = cs[i];
    double e1[3], e2[3];
    for (int k = 0; k < 3; ++k) { e1[k] = c.v[1][k] - c.v[0][k]; e2[k] = c.v[2][k] - c.v[0][k]; }
    cruz(e2, e1, normal[i].data());
    const double l = std::sqrt(punto(normal[i].data(), normal[i].data()));
    if (l > 1e-9) for (auto& x : normal[i]) x /= l;
    static const int b3[3][2] = {{0, 1}, {1, 2}, {2, 0}}, b4[4][2] = {{0, 1}, {1, 3}, {3, 2}, {2, 0}};
    for (int e = 0; e < c.n; ++e) {
      const int* b = c.n == 4 ? b4[e] : b3[e];
      int x = b[0], y = b[1];
      auto pos = [&](int k) { return P{int(c.v[k][0]), int(c.v[k][1]), int(c.v[k][2])}; };
      if (pos(y) < pos(x)) std::swap(x, y);
      const P p = pos(x), q = pos(y);
      if (p == q) continue;
      const Lado este{int(i), {{c.uv[x][0], c.uv[x][1]}, {c.uv[y][0], c.uv[y][1]}}};
      auto& otros = lados[{p[0], p[1], p[2], q[0], q[1], q[2], c.pag, c.fila}];
      for (const auto& o : otros) {
        bool sigue = punto(normal[i].data(), normal[std::size_t(o.cara)].data()) > 0.9;
        for (int k = 0; k < 2 && sigue; ++k) sigue = std::abs(o.uv[k][0] - este.uv[k][0]) <= 1 && std::abs(o.uv[k][1] - este.uv[k][1]) <= 1;
        if (sigue) padre[std::size_t(raiz(int(i)))] = raiz(o.cara);
      }
      otros.push_back(este);
    }
  }
  std::map<int, std::vector<int>> grupos;
  for (std::size_t i = 0; i < cs.size(); ++i) grupos[raiz(int(i))].push_back(int(i));
  for (const auto& [r, g] : grupos) {
    Imagen im;
    im.pag = cs[std::size_t(r)].pag; im.fila = cs[std::size_t(r)].fila; im.modelo = modelo; im.puerta = puerta;
    int a[4] = {255, 255, 0, 0};
    std::map<std::uint32_t, int> materiales;
    double voto[8]{}, peso = 0, mu = 0, mv = 0;
    for (const int i : g) {
      const auto& c = cs[std::size_t(i)];
      ++materiales[c.material];
      for (int k = 0; k < c.n; ++k) { a[0] = std::min(a[0], c.uv[k][0]); a[1] = std::min(a[1], c.uv[k][1]); a[2] = std::max(a[2], c.uv[k][0]); a[3] = std::max(a[3], c.uv[k][1]); }

      const double du1 = c.uv[1][0] - c.uv[0][0], dv1 = c.uv[1][1] - c.uv[0][1], du2 = c.uv[2][0] - c.uv[0][0], dv2 = c.uv[2][1] - c.uv[0][1], det = du1 * dv2 - du2 * dv1;
      if (std::fabs(det) < 1) continue;
      double pu[3], pv[3];
      for (int k = 0; k < 3; ++k) {
        const double e1 = c.v[1][k] - c.v[0][k], e2 = c.v[2][k] - c.v[0][k];
        pu[k] = (e1 * dv2 - e2 * dv1) / det; pv[k] = (e2 * du1 - e1 * du2) / det;
      }
      const double w = std::fabs(det) * (c.n - 2);
      peso += w; mu += w * std::sqrt(punto(pu, pu)); mv += w * std::sqrt(punto(pv, pv));
      const auto& n = normal[std::size_t(i)];
      if (std::fabs(n[1]) > 0.7) { voto[0] += w * 1e-3; continue; }
      const double der[3] = {-n[2], 0, n[0]};
      int o = std::fabs(punto(pu, der)) >= std::fabs(pu[1]) ? 0 : 1;
      if (o ? pu[1] < 0 : punto(pu, der) < 0) o |= 2;
      if (o & 1 ? punto(pv, der) < 0 : pv[1] < 0) o |= 4;
      voto[o] += w;
    }
    if (peso <= 0) continue;

    for (int k = 0; k < 2; ++k) { if (a[k] % 8 == 1) --a[k]; if ((a[2 + k] + 1) % 8 == 7) ++a[2 + k]; if ((a[2 + k] + 1) % 8 == 1 && a[2 + k] - a[k] > 8) --a[2 + k]; }
    im.u = a[0]; im.v = a[1]; im.w = a[2] - a[0] + 1; im.h = a[3] - a[1] + 1;
    if (im.w < 14 || im.h < 14) continue;
    im.orient = int(std::max_element(voto, voto + 8) - voto);
    im.usos = int(g.size());
    im.material = std::max_element(materiales.begin(), materiales.end(), [](const auto& x, const auto& y) { return x.second < y.second; })->first;
    const double lu = mu / peso * im.w, lv = mv / peso * im.h;
    im.mw = im.orient & 1 ? lv : lu; im.mh = im.orient & 1 ? lu : lv;
    im.puerta = puerta && im.mw >= 90 && im.mh >= 170;
    out.push_back(std::move(im));
  }
}
}

constexpr std::uint32_t kBitsMaterial = 0x7fffffffu & ~0xffffu & ~0x07c00000u & ~0x200000u;

inline std::vector<Imagen> buscarImagenes(const Mapa& m) {
  using detalle::CaraTex;
  std::vector<Imagen> todas;
  for (std::size_t i = 0; i < m.escenas.size(); ++i) {
    if (!m.escenas[i] || m.salas[i].banco) continue;
    const std::size_t ini = zr32(&m.wld[16]) + zr32(&m.wld[zr32(&m.wld[8]) + 4 * i]);
    std::vector<CaraTex> cs;
    const auto& secs = m.escenas[i]->sections();
    for (std::size_t k = 0; k < secs.size(); ++k)
      for (std::size_t j = 0; j < secs[k].polygons.size(); ++j) {
        const auto& p = secs[k].polygons[j];
        if (!p.renderable || p.degenerate || !(p.texture_page & 0x80)) continue;
        CaraTex c;
        c.n = p.quad ? 4 : 3;
        c.pag = paginaReal(p.texture_page, m.escenas[i]->texturePageMask(), m.mascaraVlf) & 31;
        c.fila = (p.clut >> 6) - 480;
        c.material = zr32(&m.wld[ini + zr32(&m.wld[ini + 4 + 4 * k]) + 0x2c + 16 * j]) & kBitsMaterial;
        for (int q = 0; q < c.n; ++q) {
          const auto& v = secs[k].vertices[p.vertex_indices[std::size_t(q)]];
          c.v[q][0] = v.x; c.v[q][1] = v.y; c.v[q][2] = v.z; c.uv[q][0] = p.uv[std::size_t(q)].u; c.uv[q][1] = p.uv[std::size_t(q)].v;
        }
        cs.push_back(c);
      }
    detalle::juntarDibujos(cs, "", false, todas);
  }

  auto nombrePuerta = [](const std::string& n) { return n.find("DOOR") != std::string::npos || n.find("GATE") != std::string::npos || n.find("BAYDR") != std::string::npos; };
  std::set<std::pair<std::string, std::uint32_t>> modelos;
  std::set<std::string> puertas;
  for (const auto& o : m.objetos)
    if (!o.fuenteModelo.empty() && o.fuenteModelo.find(".HMD") == std::string::npos && !o.salas.empty() && o.salas[0] < m.escenas.size() && m.escenas[o.salas[0]]) {
      modelos.insert({o.fuenteModelo, m.escenas[o.salas[0]]->texturePageMask()});
      if (o.cat == Categoria::Puerta) puertas.insert(o.fuenteModelo);
    }
  for (const auto& [n, b] : m.modelos)
    if (nombrePuerta(n) && n.find(".HMD") == std::string::npos)
      for (const auto& e : m.escenas) if (e) modelos.insert({n, e->texturePageMask()});
  for (const auto& [nombre, mascara] : modelos) {
    const auto it = m.modelos.find(nombre);
    if (it == m.modelos.end()) continue;
    std::vector<CaraTex> cs;
    auto cara = [&](int n, std::uint16_t pagina, std::uint16_t clut, const auto& uv, const auto& pos) {
      if ((clut & 63) != 48 || clut >> 6 < 480) return;
      CaraTex c;
      c.n = n; c.pag = pagina & 31; c.fila = (clut >> 6) - 480;
      for (int q = 0; q < n; ++q) { const auto& v = pos(q); c.v[q][0] = v.x; c.v[q][1] = v.y; c.v[q][2] = v.z; c.uv[q][0] = uv[std::size_t(q)].u; c.uv[q][1] = uv[std::size_t(q)].v; }
      cs.push_back(c);
    };
    try {
      if (nombre.find(".GMD") != std::string::npos) {
        const auto g = GmdModel::parse(it->second);
        for (const auto& t : g.triangles()) {
          if (t.degenerate || t.semi_transparent || (t.texture_page == 0 && t.clut == 0) || (t.texture_page >> 7 & 3) != 1) continue;
          if (std::any_of(t.vertex_indices.begin(), t.vertex_indices.end(), [&](std::uint8_t x) { return x >= g.vertices().size(); })) continue;
          cara(3, paginaReal(t.texture_page, mascara, m.mascaraVlf), t.clut, t.uv, [&](int q) { return g.vertices()[t.vertex_indices[std::size_t(q)]]; });
        }
      } else {
        const auto e = EmdScene::parse(it->second);
        const std::uint32_t suya = e.texturePageMask() ? e.texturePageMask() : mascara;
        for (const auto& s : e.sections())
          for (const auto& p : s.polygons)
            if (p.renderable && !p.degenerate && !p.duplicate && (p.texture_page & 0x80))
              cara(p.quad ? 4 : 3, paginaReal(p.texture_page, suya, m.mascaraVlf), p.clut, p.uv, [&](int q) { return s.vertices[p.vertex_indices[std::size_t(q)]]; });
      }
    } catch (const std::exception&) { continue; }
    detalle::juntarDibujos(cs, nombre.substr(0, nombre.find('.')), nombrePuerta(nombre) || puertas.count(nombre), todas);
  }

  std::map<std::array<int, 6>, Imagen> unicos;
  for (auto& x : todas) {
    auto [it, nuevo] = unicos.emplace(std::array<int, 6>{x.pag, x.fila, x.u, x.v, x.w, x.h}, x);
    if (nuevo) continue;
    const int usos = it->second.modelo == x.modelo && !x.modelo.empty() ? std::max(it->second.usos, x.usos) : it->second.usos + x.usos;
    if (x.usos > it->second.usos) it->second = x;
    it->second.usos = usos;
  }
  std::vector<Imagen> v;
  for (auto& [k, x] : unicos) {
    bool trozo = false;
    for (const auto& [k2, y] : unicos)
      trozo = trozo || (&y != &x && !x.puerta && y.pag == x.pag && y.fila == x.fila && y.u <= x.u && y.v <= x.v && y.u + y.w >= x.u + x.w && y.v + y.h >= x.v + x.h &&
                        (y.usos * std::size_t(y.w * y.h) >= x.usos * std::size_t(x.w * x.h) || x.usos < 3));

    for (const auto& [k2, y] : unicos) {
      if (trozo || &y == &x || x.puerta || y.pag != x.pag || y.fila != x.fila || (y.orient ^ x.orient) & 1 || y.w * y.h < x.w * x.h || y.usos < x.usos || (y.usos == x.usos && y.w * y.h == x.w * x.h && k2 > k)) continue;
      const int dx = std::min(x.u + x.w, y.u + y.w) - std::max(x.u, y.u), dy = std::min(x.v + x.h, y.v + y.h) - std::max(x.v, y.v);
      trozo = dx > 0 && dy > 0 && dx * dy * 10 >= x.w * x.h * 7;
    }
    if (trozo) continue;
    const auto& vram = m.vram[0];
    const int px = (x.pag & 15) * 64, py = (x.pag >> 4) * 256, cy = 480 + x.fila;
    int vacios = 0;
    for (int b = x.v; b < x.v + x.h; ++b)
      for (int a = x.u; a < x.u + x.w; ++a) {
        const std::uint16_t t = vram[std::size_t((py + b) * 1024 + px + a / 2)];
        vacios += vram[std::size_t(cy * 1024 + 768 + (a & 1 ? t >> 8 : t & 255))] == 0;
      }
    if (vacios > x.w * x.h * 97 / 100) continue;
    x.agujeros = vacios > 0;
    v.push_back(x);
  }

  auto grupo = [](const Imagen& x) { return x.puerta ? 0 : x.mh >= 280 && x.mh <= 650 && x.mw >= 110 && x.mw <= 650 && x.mh >= x.mw * 0.8 && x.usos <= 60 ? 1 : 2; };
  std::stable_sort(v.begin(), v.end(), [&](const Imagen& a, const Imagen& b) {
    if (grupo(a) != grupo(b)) return grupo(a) < grupo(b);
    return a.mw * a.mh > b.mw * b.mh;
  });
  return v;
}

inline const std::vector<Imagen>& imagenes(const Mapa& m) {
  static std::string de;
  static std::vector<Imagen> v;
  if (de != m.ruta) { v = buscarImagenes(m); de = m.ruta; logf("dibujos de %s: %zu\n", m.ruta.c_str(), v.size()); }
  return v;
}
inline const Imagen* imagenDe(const Mapa& m, const Piel& p) {
  for (const auto& x : imagenes(m)) if (x.pag == p.pag && x.fila == p.fila && x.u == p.u && x.v == p.v && x.w == p.w && x.h == p.h) return &x;
  return nullptr;
}
inline Piel pielDe(const Imagen& x) {
  Piel p;
  p.pag = x.pag; p.fila = x.fila; p.u = x.u; p.v = x.v; p.w = x.w; p.h = x.h; p.orient = x.orient; p.agujeros = x.agujeros;
  return p;
}

inline void repetir(Piel& p, const Imagen* x, double ancho, double alto) {
  double mw = x ? x->mw : 0, mh = x ? x->mh : 0;
  if (x && ((x->orient ^ p.orient) & 1)) std::swap(mw, mh);
  p.nx = mw > 1 ? std::clamp(int(std::lround(ancho / mw)), 1, kMaxVeces) : 1;
  p.ny = mh > 1 ? std::clamp(int(std::lround(alto / mh)), 1, kMaxVeces) : 1;
}

inline std::uint16_t luzDeSala(const Mapa& m, std::size_t sala, double x, double y, double z, int brillo) {
  struct Luz { float p[3], c[3]; };
  static std::string de;
  static std::map<std::size_t, std::vector<Luz>> salas;
  if (de != m.ruta) { salas.clear(); de = m.ruta; }
  auto [it, nueva] = salas.try_emplace(sala);
  if (nueva && sala < m.escenas.size() && m.escenas[sala])
    for (const auto& s : m.escenas[sala]->sections()) {
      std::vector<bool> visto(s.vertices.size(), false);
      for (const auto& p : s.polygons) if (p.renderable) for (int k = 0; k < (p.quad ? 4 : 3); ++k) visto[p.vertex_indices[std::size_t(k)]] = true;
      for (std::size_t k = 0; k < visto.size(); ++k) if (const auto& v = s.vertices[k]; visto[k]) it->second.push_back({{float(v.x), float(v.y), float(v.z)}, {float(v.color & 31), float(v.color >> 5 & 31), float(v.color >> 10 & 31)}});
    }
  double t = 0, c[3]{};
  for (const auto& l : it->second) {
    const double d2 = (l.p[0] - x) * (l.p[0] - x) + (l.p[1] - y) * (l.p[1] - y) + (l.p[2] - z) * (l.p[2] - z) + 3600, w = 1 / (d2 * d2);
    t += w;
    for (int k = 0; k < 3; ++k) c[k] += w * l.c[k];
  }
  const double k = (t > 0 ? 1 / t : 0) * brillo / 100.0 * luzQueQueda(m.geo, x, y, z);
  std::uint16_t r = 0;
  for (int q = 0; q < 3; ++q) r = std::uint16_t(r | std::uint16_t(std::clamp(int(std::lround((t > 0 ? c[q] : 16) * (t > 0 ? k : brillo / 100.0))), 0, 31) << (5 * q)));
  return r;
}

}

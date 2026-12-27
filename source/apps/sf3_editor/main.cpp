#include "glad.h"
#include <SDL.h>

#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_sdl2.h"

#include "camara.hpp"
#include "copia.hpp"
#include "estilo.hpp"
#include "geometria.hpp"
#include "giros.hpp"
#include "mapa.hpp"
#include "nombres.hpp"
#include "registro.hpp"
#include "render.hpp"
#include "texturas.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#endif

using namespace editor;
namespace fs = std::filesystem;

namespace {

struct Seleccion {
  enum Tipo { Nada, Sala, Objeto, SalidaLinea, Muro } tipo = Nada;
  int indice = -1;
  bool operator==(const Seleccion& o) const { return tipo == o.tipo && indice == o.indice; }
  bool operator!=(const Seleccion& o) const { return !(*this == o); }
};

struct Capas {
  bool salas = true, objetos = true, semitransparentes = true, marcadores = true, etiquetas = true;
  bool alambre = false, sinTextura = false, carasTraseras = true, niebla = false, cajasSalas = false;
  bool cambios = true;
  bool invisibles = false;
  bool delJuego = false;
  bool categoria[int(Categoria::Cuantas)];
  Capas() { for (auto& c : categoria) c = true; }
};

struct EntradaMapa {
  std::string ruta, codigo, nombre;
  TipoMapa tipo = TipoMapa::Otro;
};

struct Vista {
  GLuint tex = 0;
  int w = 0, h = 0;
};

double rayoEsfera(const double o[3], const double d[3], const double c[3], double r) {
  const double oc[3] = {o[0] - c[0], o[1] - c[1], o[2] - c[2]};
  const double b = oc[0] * d[0] + oc[1] * d[1] + oc[2] * d[2];
  const double cc = oc[0] * oc[0] + oc[1] * oc[1] + oc[2] * oc[2] - r * r;
  const double h = b * b - cc;
  if (h < 0) return -1;
  const double t = -b - std::sqrt(h);
  return t > 0 ? t : -1;
}

std::string fmtMiles(long long v) {
  std::string s = std::to_string(v < 0 ? -v : v), out;
  int n = 0;
  for (auto it = s.rbegin(); it != s.rend(); ++it) {
    if (n && n % 3 == 0) out.insert(out.begin(), '.');
    out.insert(out.begin(), *it);
    ++n;
  }
  return v < 0 ? "-" + out : out;
}

void guardarCaptura(const std::string& ruta, int w, int h) {
  std::vector<std::uint8_t> px(std::size_t(w) * h * 3);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadBuffer(GL_BACK);
  glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, px.data());
  SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 24, SDL_PIXELFORMAT_RGB24);
  for (int y = 0; y < h; ++y)
    std::memcpy(static_cast<std::uint8_t*>(s->pixels) + std::size_t(y) * s->pitch, px.data() + std::size_t(h - 1 - y) * w * 3, std::size_t(w) * 3);
  SDL_SaveBMP(s, ruta.c_str());
  SDL_FreeSurface(s);
  logf("captura: %s\n", ruta.c_str());
}

}

class Editor {
 public:
  fs::path dirExe;
  std::unique_ptr<sf::disc::Iso9660Image> disco;
  std::string rutaDisco;
  std::vector<EntradaMapa> mapas;
  int mapaActual = -1;
  Mapa mapa;
  Gpu gpu;
  Camara cam;
  Capas capas;
  Seleccion sel, encima;
  std::vector<bool> salaOculta;
  bool soloSeleccion = false;
  std::string filtroMapas;
  char filtroBuf[64]{};
  char filtroObjBuf[64]{};
  std::map<std::string, Vista> vistas;
  std::string vistaVieja, vistaNueva;
  int listaMapas = 0;
  double vistaT = -10;
  bool verAyuda = false, verArchivos = false, verAcercaDe = false;
  double ayudaAbierta = 0, archivosAbierta = 0, acercaAbierta = 0;
  std::string aviso;
  double avisoT = -10;
  double fps = 0;
  int W = 1600, H = 900;
  int VX = 0, VY = 0, VW = 1, VH = 1;
  bool enVista3D(double x, double y) const { return x >= VX && y >= VY && x < VX + VW && y < VY + VH; }

  bool mirando = false, paneando = false, orbitando = false;
  double pivote[3]{};
  int pestanaIzq = 0;

  Copia copia;
  fs::path dirCopias;
  std::vector<std::string> copias;
  enum class Herramienta { Elegir, Salida, Caja, Arma, Chaleco, Piezas, Muro, MuroNegro, MuroTextura, CajaMuro } herr = Herramienta::Elegir;

  Alcance alcance = Alcance::Pieza;
  std::set<std::int32_t> carasSel;
  std::vector<std::int32_t> carasEncima;
  std::int32_t caraEncima = -1;
  Alcance alcanceEncima = Alcance::Pieza;
  int altoMuro = 400;
  bool hayPrimero = false;
  double primero[3]{};
  int fundidoMuro = 500;
  int cajaTipo = 0;
  Piel pielNueva;
  bool cogiendo = false;
  int salaGaleria = -1;
  static bool esPared(Herramienta h) { return h == Herramienta::Muro || h == Herramienta::MuroNegro || h == Herramienta::MuroTextura; }
  static bool esMuro(Herramienta h) { return esPared(h) || h == Herramienta::CajaMuro; }
  int tipoNuevo() const { return herr == Herramienta::MuroNegro ? 1 : herr == Herramienta::MuroTextura ? 2 : herr == Herramienta::CajaMuro ? cajaTipo : 0; }
  static const char* aspectoMuro(const Muro& w) { return w.textura ? "con textura" : w.negro ? (w.caja ? "negra" : "negro") : "invisible"; }
  void ponerHerramienta(Herramienta h) {
    herr = h; hayPrimero = false; carasEncima.clear(); caraEncima = -1; apuntando = girando = cogiendo = false;
    if (h != Herramienta::Piezas) carasSel.clear(); else sel = {};
  }
  std::uint32_t contenidoCaja = 4, contenidoArma = 4;
  bool arrastrando = false, arrastreGuardado = false;

  bool giroFijo = false;
  int giroNuevo = 0, giroCaja = 0;
  bool apuntando = false, apunteMovido = false;
  double puntoApunte[3]{};
  int salaApunte = -1, miraApunte = 0;

  bool girando = false, giroGuardado = false;
  int mira0 = 0;
  std::int16_t giro0[9]{};
  Muro muro0;
  bool hayFantasma = false;
  double fantasma[3]{};
  int salaFantasma = -1;
  bool capaComprobadas = true;
  struct Estado {
    std::vector<Objeto> objetos;
    std::vector<Trozo> trozos;
    std::vector<Clase> clases;
    int jugador = -1;
    std::vector<Salida> salidas;
    Geo geo;
  };
  std::vector<Estado> pilaDeshacer, pilaRehacer;
  std::function<void()> accionPendiente;
  bool preguntarGuardar = false;
  double preguntaAbierta = 0;
  bool verLimpiar = false, quitarSalidas = true, quitarCajas = true, quitarArmas = true;
  double limpiarAbierta = 0;

  bool editable() const { return copia.abierta; }
  bool objetoEditable(const Objeto& o) const {
    return copia.abierta && copia.binPropio && (esCajaOArma(o) || (esDecorado(o) && (o.quitado || !o.salas.empty())));
  }
  std::vector<Objeto> disco_;
  double altoDecorado = 0;
  int altoDe = -1;
  const Objeto* delDisco(int i) const {
    if (i < 0 || i >= int(mapa.objetos.size()) || esCajaOArma(mapa.objetos[std::size_t(i)])) return nullptr;
    std::size_t k = 0;
    for (int j = 0; j < i; ++j) k += !esCajaOArma(mapa.objetos[std::size_t(j)]);
    return k < disco_.size() ? &disco_[k] : nullptr;
  }
  static bool decoradoCambiado(const Objeto& o, const Objeto& d) {
    return esDecorado(o) && (o.quitado || std::memcmp(o.pos, d.pos, sizeof o.pos) != 0 || std::memcmp(o.giro, d.giro, sizeof o.giro) != 0);
  }
  bool selEditable() const {
    if (sel.tipo == Seleccion::SalidaLinea) return copia.abierta && sel.indice >= 0 && sel.indice < int(copia.salidas.size());
    if (sel.tipo == Seleccion::Objeto && sel.indice >= 0 && sel.indice < int(mapa.objetos.size())) return objetoEditable(mapa.objetos[std::size_t(sel.indice)]);
    if (sel.tipo == Seleccion::Muro) return copia.abierta && sel.indice >= 0 && sel.indice < int(mapa.geo.muros.size());
    return false;
  }
  bool selGirable() const { return selEditable() && !(sel.tipo == Seleccion::Objeto && mapa.objetos[std::size_t(sel.indice)].quitado); }
  static bool esArena(TipoMapa t) { return t == TipoMapa::Minijuego || t == TipoMapa::DosJugadores; }
  bool hayCopia(const std::string& codigo) const { return std::find(copias.begin(), copias.end(), codigo) != copias.end(); }
  void refrescarCopias() { copias = listarCopias(dirCopias); }
  int indiceMapa(const std::string& codigo) const {
    for (int i = 0; i < int(mapas.size()); ++i) if (mapas[std::size_t(i)].codigo == codigo) return i;
    return -1;
  }

  void ponerTitulo() {
    if (mapaActual < 0) return;
    const auto& em = mapas[std::size_t(mapaActual)];
    char t[256];
    std::snprintf(t, sizeof t, "Editor de mapas de Syphon Filter 3 - %s%s%s%s%s", mapa.codigo.c_str(), em.nombre.empty() ? "" : " - ", em.nombre.c_str(),
                  copia.abierta ? "  (copia multijugador)" : "", copia.cambios ? " *" : "");
    SDL_SetWindowTitle(ventana, t);
  }

  void conPermiso(std::function<void()> f) {
    if (copia.abierta && copia.cambios) { accionPendiente = std::move(f); preguntarGuardar = true; preguntaAbierta = ImGui::GetTime(); }
    else f();
  }

  bool abrirCopia(const std::string& codigo, bool crearSiNo) {
    const int i = indiceMapa(codigo);
    if (i < 0) { avisar("La arena " + codigo + " no está en el disco."); return false; }
    copia = {};
    if (!abrir(i)) return false;
    if (!esArena(mapa.tipo)) { avisar("Solo las arenas del modo multijugador tienen copia."); return false; }
    disco_ = objetosDisco(mapa);
    Copia c;
    c.codigo = codigo;
    c.base = mapa.ruta;
    c.carpeta = dirCopias / codigo;
    std::string base;
    bool binPropio = false;
    int enderezadas = 0;
    if (leerMapaTxt(c.carpeta, base, binPropio)) {
      c.salidas = leerSalidas(c.carpeta / "salidas.txt", codigo);
      c.binPropio = binPropio;
      if (binPropio) {
        std::ifstream f(c.carpeta / (codigo + ".BIN"), std::ios::binary);
        std::vector<std::uint8_t> b((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        std::string motivo;
        if (b.empty() || !binReescribible(b, motivo)) { avisar("El .BIN de la copia de " + codigo + " no se pudo leer (" + (b.empty() ? std::string("vacío") : motivo) + ")."); return false; }
        try { leerObjetos(mapa, b); } catch (const std::exception& ex) { avisar(std::string("El .BIN de la copia no se pudo leer: ") + ex.what()); return false; }
        marcarQuitados(mapa, disco_);

        for (std::size_t k = 0; k < mapa.objetos.size(); ++k)
          if (cajaMalPuesta(mapa.objetos[k])) {
            ponerRumbo(mapa.objetos[k], anguloJuego(mapa.objetos[k].rumbo));
            ponerRegistro(mapa.objetos[k]);
            geometriaObjeto(mapa, mapa.objetos[k], mapa.trozosObj[k]);
            ++enderezadas;
          }
        int malas = 0;
        mapa.geo = leerGeometria(c.carpeta / "geometria.txt", mapa, malas);
        if (malas) avisar("geometria.txt de la copia de " + codigo + ": " + std::to_string(malas) + " líneas no valen para este mapa.");
        rehacerSalas(mapa);
        gpu.subirMapa(mapa);
      }
      logf("copia %s abierta: %zu salidas, .BIN %s, %zu caras cambiadas, %zu muros\n", codigo.c_str(), c.salidas.size(), binPropio ? "propio" : "original",
           mapa.geo.caras.size(), mapa.geo.muros.size());
    } else {
      if (!crearSiNo) { avisar("No hay copia multijugador de " + codigo + "."); return false; }

      std::int32_t ini[3] = {0, 0, 0};
      if (mapa.jugador >= 0 && mapa.jugador < int(mapa.objetos.size())) std::memcpy(ini, mapa.objetos[std::size_t(mapa.jugador)].pos, sizeof ini);
      c.salidas = salidasRepartidas(codigo, ini);
      std::string motivo;
      c.binPropio = binReescribible(mapa.bin, motivo);
      if (c.binPropio) {
        std::vector<bool> fuera(mapa.objetos.size(), false);
        for (std::size_t k = 0; k < mapa.objetos.size(); ++k) fuera[k] = mapa.objetos[k].cat == Categoria::CajaArmas || mapa.objetos[k].cat == Categoria::ArmaSuelta;
        quitarObjetos(mapa, fuera);
        gpu.subirMapa(mapa);
      }
      c.abierta = true;
      copia = c;
      if (!guardarCopia()) { copia = {}; return false; }
      refrescarCopias();
      avisar("Copia multijugador de " + codigo + " creada en " + c.carpeta.string());
    }
    c.abierta = true;

    c.cambios = c.binPropio && !fs::exists(c.carpeta / "WLDEMD.HOG") && mapa.contar(Categoria::CajaArmas) + mapa.contar(Categoria::ArmaSuelta) > 0;
    const bool vieja = c.cambios;
    c.cambios = c.cambios || enderezadas > 0;
    copia = c;
    const std::string retiradas = avisoRetiradas();
    if (enderezadas) avisar((enderezadas == 1 ? std::string("Una caja estaba mal puesta (de canto) y se ha enderezado") : std::to_string(enderezadas) + " cajas estaban mal puestas (de canto) y se han enderezado") + ": guarda la copia para que salgan bien en el juego." + (retiradas.empty() ? "" : " " + retiradas));
    else if (vieja) avisar("Copia de una versión anterior: guárdala para que sus cajas y armas se puedan coger." + (retiradas.empty() ? "" : " " + retiradas));
    else if (!retiradas.empty()) avisar(retiradas);
    pilaDeshacer.clear(); pilaRehacer.clear();
    sel = {}; ponerHerramienta(Herramienta::Elegir);
    pestanaPedida = 3;
    ponerTitulo();
    return true;
  }

  bool haySuelo(const std::int32_t p[3], int& sala, double caida = 400) const {
    double ys = 0;
    return sueloBajo(mapa, p[0], p[1], p[2], ys, sala) && p[1] - ys < caida;
  }

  std::string arreglarSinSuelo() {
    if (mapa.geo.caras.empty()) return {};
    std::vector<std::pair<const std::int32_t*, int>> buenas;
    int sala = -1, salidasMal = 0, cosasMal = 0, movidos = 0, perdidos = 0;
    for (const auto& q : copia.salidas) { if (haySuelo(q.p, sala)) buenas.push_back({q.p, sala}); else ++salidasMal; }
    for (std::size_t i = 0; i < mapa.objetos.size(); ++i) {
      const auto& o = mapa.objetos[i];
      const bool inicio = o.cat == Categoria::Salida || int(i) == mapa.jugador;
      if ((!inicio && !esCajaOArma(o)) || haySuelo(o.pos, sala)) continue;
      if (!inicio) { ++cosasMal; continue; }
      if (buenas.empty()) { ++perdidos; continue; }
      const auto [pos, s] = buenas[std::size_t(movidos) % buenas.size()];
      const std::int32_t p[3] = {pos[0], pos[1], pos[2]};
      if (!movidos++) antesDeCambiar();
      moverObjeto(i, p, s);
    }
    std::string r;
    auto di = [&](int n, const char* uno, const char* varios) { if (n) r += (r.empty() ? "" : " ") + (n == 1 ? std::string(uno) : std::to_string(n) + varios); };
    di(perdidos, "El inicio del mapa se ha quedado sin suelo y no hay ninguna salida con suelo: la partida no empezará.", " inicios del mapa se han quedado sin suelo y no hay ninguna salida con suelo: la partida no empezará.");
    di(movidos, "El inicio del mapa se había quedado sin suelo: movido a una salida.", " inicios del mapa se habían quedado sin suelo: movidos a las salidas.");
    di(salidasMal, "Hay una salida sin suelo debajo.", " salidas no tienen suelo debajo.");
    di(cosasMal, "Hay una caja o arma sin suelo debajo.", " cajas o armas no tienen suelo debajo.");
    return r;
  }

  std::string revisarGiros() const {
    std::string r;
    int paredes = 0, cajas = 0;
    for (const auto& q : copia.salidas) {
      const std::int32_t p[3] = {q.p[0], q.p[1] - kAlturaPie, q.p[2]};
      paredes += q.rumbo >= 0 && paredDelante(mapa, p, q.rumbo) < kParedCerca;
    }
    for (const auto& o : mapa.objetos) {
      if (o.cat != Categoria::CajaArmas) continue;
      const auto l = ladosLibres(mapa, o.pos, miraDe(o), o.indice);
      cajas += std::none_of(l.begin(), l.end(), [](bool b) { return b; });
    }
    if (paredes) r += paredes == 1 ? "Una salida mira a la pared." : std::to_string(paredes) + " salidas miran a la pared.";
    if (cajas) r += std::string(r.empty() ? "" : " ") + (cajas == 1 ? "A una caja no se puede llegar." : "A " + std::to_string(cajas) + " cajas no se puede llegar.");
    return r;
  }

  static constexpr std::size_t kSalidasMinimas = 2;
  std::string avisoPocasSalidas() const {
    if (copia.salidas.size() >= kSalidasMinimas) return {};
    return copia.salidas.empty() ? "No hay salidas: el juego usará las automáticas." : "Solo hay una salida y hacen falta 2: el juego usará las automáticas.";
  }

  std::string avisoRetiradas() const {
    const auto n = std::count_if(mapa.objetos.begin(), mapa.objetos.end(), [](const Objeto& o) { return esCajaOArma(o) && contenidoRetirado(o.palabras[9], o.cat == Categoria::CajaArmas); });
    if (!n) return {};
    return (n == 1 ? std::string("Una caja o arma lleva") : std::to_string(n) + " cajas o armas llevan") + " AU300, K3G4, BALLESTA o LANZALLAMAS: en multijugador ya no se usan.";
  }

  bool hayCajasDelPort() const { return std::any_of(mapa.objetos.begin(), mapa.objetos.end(), [](const Objeto& o) { return o.claseId == 0x48 && (esEspecial(o) || esMunicion(o)); }); }
  int cajasQueDaranMunicion() const {
    if (hayCajasDelPort()) return 0;
    return int(std::count_if(mapa.objetos.begin(), mapa.objetos.end(), [](const Objeto& o) { return o.claseId == 0x48 && cajaDeArmaNormal(o.palabras[9]); }));
  }

  bool guardarCopia() {
    if (!copia.abierta) return false;
    std::string ojo = copia.binPropio ? arreglarSinSuelo() : std::string();
    if (const auto g = revisarGiros(); !g.empty()) ojo += (ojo.empty() ? "" : " ") + g;
    if (const auto g = avisoRetiradas(); !g.empty()) ojo += (ojo.empty() ? "" : " ") + g;
    if (const auto g = avisoPocasSalidas(); !g.empty()) ojo += (ojo.empty() ? "" : " ") + g;
    std::error_code ec;
    fs::create_directories(copia.carpeta, ec);
    if (ec) { avisar("No se pudo crear " + copia.carpeta.string() + ": " + ec.message()); return false; }
    if (copia.binPropio) {
      std::string err;
      const auto b = escribirBin(mapa, err);
      if (b.empty()) { avisar("No se pudo escribir el .BIN: " + err); return false; }
      if (!escribirBytes(copia.carpeta / (copia.codigo + ".BIN"), b)) { avisar("No se pudo guardar " + copia.codigo + ".BIN"); return false; }

      const auto d = escribirDlfCopia(mapa, b, err);
      if (d.empty()) { avisar("No se pudo escribir DLF.RFF: " + err); return false; }

      if (!escribirBytes(copia.carpeta / "WLDEMD.HOG", escribirWld(mapa, planificarZonas(mapa)))) { avisar("No se pudo guardar WLDEMD.HOG"); return false; }
      if (!escribirBytes(copia.carpeta / "DLF.RFF", d)) { avisar("No se pudo guardar DLF.RFF"); return false; }
      if (mapa.geo.vacia()) { if (!borrarArchivo(copia.carpeta / "geometria.txt")) { avisar("No se pudo borrar geometria.txt"); return false; } }
      else if (!escribirTexto(copia.carpeta / "geometria.txt", textoGeometria(mapa.geo))) { avisar("No se pudo guardar geometria.txt"); return false; }
    }
    if (!escribirTexto(copia.carpeta / "salidas.txt", textoSalidas(copia)) || !escribirTexto(copia.carpeta / "mapa.txt", textoMapa(copia, mapa))) {
      avisar("No se pudo guardar la copia en " + copia.carpeta.string());
      return false;
    }
    copia.cambios = false;
    logf("copia %s guardada: %zu salidas, %d cajas, %d armas/chalecos, %zu objetos\n", copia.codigo.c_str(), copia.salidas.size(), mapa.contar(Categoria::CajaArmas),
         mapa.contar(Categoria::ArmaSuelta), mapa.objetos.size());
    if (!ojo.empty()) logf("aviso al guardar: %s\n", ojo.c_str());
    avisar(ojo.empty() ? "Guardado: " + copia.carpeta.string() : "Guardado. " + ojo);
    ponerTitulo();
    return true;
  }

  void cerrarCopia() {
    const std::string cod = copia.codigo;
    copia = {};
    pilaDeshacer.clear(); pilaRehacer.clear();
    ponerHerramienta(Herramienta::Elegir);
    const int i = indiceMapa(cod);
    if (i >= 0) abrir(i, false);
  }

  Estado estadoActual() const { return {mapa.objetos, mapa.trozosObj, mapa.clases, mapa.jugador, copia.salidas, mapa.geo}; }
  void ponerEstado(Estado e) {
    girando = false;
    mapa.objetos = std::move(e.objetos); mapa.trozosObj = std::move(e.trozos); mapa.clases = std::move(e.clases); mapa.jugador = e.jugador;
    copia.salidas = std::move(e.salidas);
    if (!(mapa.geo == e.geo)) { mapa.geo = std::move(e.geo); rehacerSalas(mapa); caraEncima = -1; }
    else juntar(mapa);
    gpu.subirMapa(mapa);
    if (sel.tipo == Seleccion::Objeto && sel.indice >= int(mapa.objetos.size())) sel = {};
    if (sel.tipo == Seleccion::SalidaLinea && sel.indice >= int(copia.salidas.size())) sel = {};
    if (sel.tipo == Seleccion::Muro && sel.indice >= int(mapa.geo.muros.size())) sel = {};
  }
  void antesDeCambiar() {
    pilaDeshacer.push_back(estadoActual());
    if (pilaDeshacer.size() > 200) pilaDeshacer.erase(pilaDeshacer.begin());
    pilaRehacer.clear();
    copia.cambios = true;
    ponerTitulo();
  }
  void deshacer() {
    if (pilaDeshacer.empty()) return;
    pilaRehacer.push_back(estadoActual());
    ponerEstado(std::move(pilaDeshacer.back()));
    pilaDeshacer.pop_back();
    copia.cambios = true;
    ponerTitulo();
  }
  void rehacer() {
    if (pilaRehacer.empty()) return;
    pilaDeshacer.push_back(estadoActual());
    ponerEstado(std::move(pilaRehacer.back()));
    pilaRehacer.pop_back();
    copia.cambios = true;
    ponerTitulo();
  }

  bool sueloBajoRaton(double px, double py, double hit[3], int& sala) {
    double o[3], d[3];
    cam.rayo(px - VX, py - VY, VW, VH, o, d);
    double mejor = 1e30;
    for (const auto& t : mapa.triSel) {
      if (t.dueno < 0 || !t.suelo || !salaVisible(t.dueno)) continue;
      const double h = rayoTri(o, d, t.a, t.b, t.c);
      if (h > 0 && h < mejor) { mejor = h; sala = t.dueno; }
    }
    if (mejor > 1e29) return false;
    for (int k = 0; k < 3; ++k) hit[k] = o[k] + d[k] * mejor;
    return true;
  }

  static int alturaSobreSuelo(Herramienta h) { return h == Herramienta::Salida ? kAlturaPie : (h == Herramienta::Arma || h == Herramienta::Chaleco) ? 60 : 0; }
  static int alturaSobreSuelo(const Objeto& o) { return o.cat == Categoria::ArmaSuelta ? 60 : 0; }

  bool cabenZonas(int faltabanAntes) {
    const auto p = planificarZonas(mapa);
    if (p.faltan <= faltabanAntes) return true;
    const std::string s = "No cabe: " + p.error + (p.error.rfind("en la sala", 0) == 0 ? ". Quita algo de ESA sala (piezas, muros, cajas): cada una tiene su propio sitio." : ".");
    if (aviso != s || ImGui::GetTime() - avisoT > 2.0) avisar(s);
    return false;
  }

  bool moverObjeto(std::size_t i, const std::int32_t p[3], int sala) {
    auto& o = mapa.objetos[i];
    const int faltaban = planificarZonas(mapa).faltan;
    const std::int32_t antes[3] = {o.pos[0], o.pos[1], o.pos[2]};
    const auto salasAntes = o.salas;
    std::memcpy(o.pos, p, 12);

    if (sala >= 0 && !(esDecorado(o) && std::find(o.salas.begin(), o.salas.end(), std::uint16_t(sala)) != o.salas.end())) o.salas = {std::uint16_t(sala)};
    ponerRegistro(o);
    const bool cabe = cabenZonas(faltaban);
    if (!cabe) { std::memcpy(o.pos, antes, 12); o.salas = salasAntes; }
    rehacerObjeto(mapa, i);
    gpu.subirMapa(mapa);
    return cabe;
  }

  void moverSeleccionA(const double hit[3], int sala) {
    if (sel.tipo == Seleccion::SalidaLinea) {
      auto& s = copia.salidas[std::size_t(sel.indice)];
      s.p[0] = std::int32_t(std::lround(hit[0])); s.p[1] = std::int32_t(std::lround(-hit[1])) + kAlturaPie; s.p[2] = std::int32_t(std::lround(hit[2]));
    } else if (sel.tipo == Seleccion::Objeto) {
      const auto& o = mapa.objetos[std::size_t(sel.indice)];
      int alto = alturaSobreSuelo(o);
      if (esDecorado(o)) {
        if (o.quitado) return;
        if (altoDe != sel.indice) {
          double ys = 0; int s = -1;
          altoDecorado = sueloBajo(mapa, o.pos[0], o.pos[1], o.pos[2], ys, s, 20) ? o.pos[1] - ys : 0;
          altoDe = sel.indice;
        }
        alto = int(std::lround(altoDecorado));
      }
      const std::int32_t p[3] = {std::int32_t(std::lround(hit[0])), std::int32_t(std::lround(-hit[1])) + alto, std::int32_t(std::lround(hit[2]))};
      moverObjeto(std::size_t(sel.indice), p, sala);
    } else if (sel.tipo == Seleccion::Muro) {
      ::Muro w = mapa.geo.muros[std::size_t(sel.indice)];
      const std::int32_t d[3] = {std::int32_t(std::lround(hit[0])) - (w.a[0] + w.b[0]) / 2, std::int32_t(std::lround(-hit[1])) - std::min(w.a[1], w.b[1]),
                                 std::int32_t(std::lround(hit[2])) - (w.a[2] + w.b[2]) / 2};
      for (int k = 0; k < 3; ++k) { w.a[k] += d[k]; w.b[k] += d[k]; }
      colocarMuro(sel.indice, w);
    }
  }

  void redibujarSalas() { rehacerSalas(mapa); gpu.subirMapa(mapa); }
  void avisarSiCambia(const std::string& s) { if (aviso != s || ImGui::GetTime() - avisoT > 2.0) avisar(s); }

  bool colocarMuro(int i, Muro w) {
    if (!w.seVe()) w.choca = true;
    if (carasMuro(w).empty()) { avisarSiCambia("Ese muro no vale: tiene que medir al menos 20 y no salirse del mapa."); return false; }
    std::vector<int> salas;
    for (const double t : {0.5, 0.25, 0.75, 0.02, 0.98}) {
      double ys = 0; int s = -1;
      if (sueloBajo(mapa, w.a[0] + (w.b[0] - w.a[0]) * t, std::max(w.a[1], w.b[1]), w.a[2] + (w.b[2] - w.a[2]) * t, ys, s, 60) && std::find(salas.begin(), salas.end(), s) == salas.end())
        salas.push_back(s);
    }
    if (salas.empty()) { avisarSiCambia("Ahí no hay suelo para el muro."); return false; }
    const int faltaban = planificarZonas(mapa).faltan;
    const auto antes = mapa.geo.muros;
    const bool nuevo = i < 0;
    const bool seVen = w.seVe() || (i >= 0 && antes[std::size_t(i)].seVe());
    if (i < 0) { mapa.geo.muros.push_back(w); i = int(mapa.geo.muros.size()) - 1; }
    int pintable = w.seVe() ? -1 : salas[0];
    for (const bool ligero : {false, true}) {
      if (ligero && (!nuevo || !w.seVe() || !w.choca)) break;
      if (ligero) w.choca = false;
      for (const int s : salas) {
        w.sala = s;
        if (w.negro ? !materialNegro(mapa, std::size_t(s)) : w.textura && !materialPiel(mapa, w)) continue;
        if (pintable < 0) pintable = s;
        mapa.geo.muros[std::size_t(i)] = w;
        if (planificarZonas(mapa).faltan > faltaban) continue;
        if (seVen) redibujarSalas();
        if (ligero) avisar("En la sala " + std::to_string(s) + (w.textura ? " queda poco sitio: el muro se ve, pero no frena al jugador. Prueba con uno más bajo, más estrecho o con otra textura."
                                                                         : " queda poco sitio: este muro tapa la vista, pero no frena al jugador. Para frenarlo, un muro invisible delante."));
        return true;
      }
    }
    w.sala = pintable < 0 ? salas[0] : pintable;
    mapa.geo.muros[std::size_t(i)] = w;
    const std::size_t pide = bytesMuro(mapa.geo.muros, std::size_t(i));
    mapa.geo.muros = antes;
    if (pintable < 0) {
      avisarSiCambia(w.textura ? "El juego no carga esa textura en la sala " + std::to_string(w.sala) + ". Elige otra: en la lista salen las de esa sala."
                               : std::string("En esa sala no hay ninguna textura con la que pintar un muro negro."));
      if (w.textura) salaGaleria = w.sala;
      return false;
    }
    if (!nuevo && antes[std::size_t(i)].sala == w.sala) mapa.geo.muros.erase(mapa.geo.muros.begin() + i);
    const std::ptrdiff_t quedan = std::max<std::ptrdiff_t>(0, planificarZonas(mapa).hueco(w.sala));
    mapa.geo.muros = antes;
    char t[200];
    std::snprintf(t, sizeof t, "No cabe: el muro ocupa %zu bytes y en la sala %d quedan %td. Quita algo de ESA sala: cada una tiene su propio sitio.", pide, w.sala, quedan);
    avisarSiCambia(t);
    return false;
  }

  static Muro muroEntre(const double p[3], const double q[3], bool caja, int alto, int giro = 0) {
    Muro w;
    w.caja = caja; w.alto = alto;
    double a[3] = {p[0], p[1], p[2]}, b[3] = {q[0], q[1], q[2]};
    if (caja && giro) {
      w.giro = giro & 4095;
      const double c = std::cos(radianes(giro)), s = std::sin(radianes(giro)), cx = (p[0] + q[0]) / 2, cz = (p[2] + q[2]) / 2, dx = (q[0] - p[0]) / 2, dz = (q[2] - p[2]) / 2;
      const double x = c * dx - s * dz, z = s * dx + c * dz;
      a[0] = cx - x; a[2] = cz - z; b[0] = cx + x; b[2] = cz + z;
    }
    for (int k = 0; k < 3; ++k) { w.a[k] = std::int32_t(std::lround(k == 1 ? -a[k] : a[k])); w.b[k] = std::int32_t(std::lround(k == 1 ? -b[k] : b[k])); }
    return w;
  }
  static double anchoMuro(const Muro& w) { return w.caja ? std::abs(double(w.b[0] - w.a[0])) : std::hypot(double(w.b[0] - w.a[0]), double(w.b[2] - w.a[2])); }
  static double altoVisto(const Muro& w) { return w.alto + std::abs(double(w.a[1] - w.b[1])); }
  void ajustarVeces(Muro& w) const { repetir(w.piel, imagenDe(mapa, w.piel), anchoMuro(w), altoVisto(w)); }

  void usarImagen(const Imagen& x) {
    if (herr == Herramienta::Elegir && sel.tipo == Seleccion::Muro && sel.indice < int(mapa.geo.muros.size())) {
      Muro q = mapa.geo.muros[std::size_t(sel.indice)];
      const int luz = q.piel.luz;
      q.textura = true; q.negro = false; q.piel = pielDe(x); q.piel.luz = luz;
      ajustarVeces(q);
      cambiarMuro(sel.indice, q);
      pielNueva = q.piel;
      return;
    }
    pielNueva = pielDe(x);
    if (x.mh > 1) altoMuro = std::clamp(int(std::lround(x.mh >= 180 ? x.mh : std::max(1.0, std::round(400 / x.mh)) * x.mh)), 60, 1200);
  }

  bool cambiarMuro(int i, const Muro& q) {
    if (mapa.geo.muros[std::size_t(i)] == q) return true;
    const bool habia = copia.cambios;
    antesDeCambiar();
    if (colocarMuro(i, q)) return true;
    pilaDeshacer.pop_back(); copia.cambios = habia; ponerTitulo();
    return false;
  }

  const Imagen* imagenEn(double px, double py) {
    double o[3], d[3];
    cam.rayo(px - VX, py - VY, VW, VH, o, d);
    double mejor = 1e30;
    const Vert* t = nullptr;
    auto mirar = [&](const Trozo& tz) {
      for (std::size_t i = 0; i + 2 < tz.op.size(); i += 3)
        if (const double h = rayoTri(o, d, &tz.op[i].x, &tz.op[i + 1].x, &tz.op[i + 2].x); h > 0 && h < mejor) { mejor = h; t = &tz.op[i]; }
    };
    if (capas.salas) for (std::size_t i = 0; i < mapa.trozosSalas.size(); ++i) if (salaVisible(int(i))) mirar(mapa.trozosSalas[i]);
    for (std::size_t i = 0; i < mapa.trozosObj.size() && i < mapa.objetos.size(); ++i) if (!mapa.objetos[i].quitado && objetoVisible(mapa.objetos[i])) mirar(mapa.trozosObj[i]);
    if (!t || (t->clut & 63) != 48 || t->clut >> 6 < 480) return nullptr;

    double e1[3], e2[3], p[3], n[3], r[3];
    for (int k = 0; k < 3; ++k) { e1[k] = (&t[1].x)[k] - (&t[0].x)[k]; e2[k] = (&t[2].x)[k] - (&t[0].x)[k]; p[k] = o[k] + d[k] * mejor - (&t[0].x)[k]; }
    detalle::cruz(e1, e2, n);
    const double nn = detalle::punto(n, n);
    if (nn < 1e-9) return nullptr;
    detalle::cruz(p, e2, r); const double a = detalle::punto(r, n) / nn;
    detalle::cruz(e1, p, r); const double b = detalle::punto(r, n) / nn;
    const double u = t[0].u + (t[1].u - t[0].u) * a + (t[2].u - t[0].u) * b, v = t[0].v + (t[1].v - t[0].v) * a + (t[2].v - t[0].v) * b;
    const Imagen* x = nullptr;
    for (const auto& i : imagenes(mapa))
      if (i.pag == (t->tpage & 31) && i.fila == (t->clut >> 6) - 480 && u >= i.u - 1 && u <= i.u + i.w && v >= i.v - 1 && v <= i.v + i.h && (!x || i.w * i.h < x->w * x->h)) x = &i;
    return x;
  }
  void cogerTextura(double px, double py) {
    cogiendo = false;
    const Imagen* x = imagenEn(px, py);
    if (!x) { avisar("Eso no tiene una textura que se le pueda poner a un muro."); return; }
    usarImagen(*x);
    if (herr != Herramienta::Elegir) avisar("Textura cogida. Ahora pon el muro: dos clics en el suelo.");
  }

  struct Galeria { GLuint tex = 0; int w = 1024, h = 0; std::string de; std::vector<std::array<int, 2>> sitio; } gal;
  void prepararGaleria() {
    if (gal.de == mapa.ruta) return;
    gal.de = mapa.ruta;
    const auto& v = imagenes(mapa);
    gal.sitio.assign(v.size(), {0, 0});
    int x = 0, y = 0, fila = 0;
    for (std::size_t i = 0; i < v.size(); ++i) {
      if (x + v[i].w > gal.w) { x = 0; y += fila + 1; fila = 0; }
      gal.sitio[i] = {x, y};
      x += v[i].w + 1; fila = std::max(fila, v[i].h);
    }
    gal.h = std::max(1, y + fila);
    std::vector<std::uint32_t> px(std::size_t(gal.w) * std::size_t(gal.h), 0);
    const auto& vram = mapa.vram[0];
    for (std::size_t i = 0; i < v.size(); ++i) {
      const int bx = (v[i].pag & 15) * 64, by = (v[i].pag >> 4) * 256, cy = 480 + v[i].fila;
      for (int b = 0; b < v[i].h; ++b)
        for (int a = 0; a < v[i].w; ++a) {
          const int u = v[i].u + a;
          const std::uint16_t t = vram[std::size_t((by + v[i].v + b) * 1024 + bx + u / 2)], c = vram[std::size_t(cy * 1024 + 768 + (u & 1 ? t >> 8 : t & 255))];
          if (c) px[std::size_t((gal.sitio[i][1] + b) * gal.w + gal.sitio[i][0] + a)] = 0xff000000u | std::uint32_t(c & 31) << 3 | std::uint32_t(c >> 5 & 31) << 11 | std::uint32_t(c >> 10 & 31) << 19;
        }
    }
    if (!gal.tex) glGenTextures(1, &gal.tex);
    glBindTexture(GL_TEXTURE_2D, gal.tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, gal.w, gal.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  }
  static bool mismoDibujo(const Imagen& x, const Piel& p) { return x.pag == p.pag && x.fila == p.fila && x.u == p.u && x.v == p.v && x.w == p.w && x.h == p.h; }

  const Imagen* galeria(int sala, const Piel& actual) {
    prepararGaleria();
    const auto& v = imagenes(mapa);
    const Imagen* pulsada = nullptr;
    std::array<bool, 32> hay{};
    for (int p = 0; p < 32; ++p) hay[std::size_t(p)] = sala >= 0 && paginaEnSala(mapa, std::size_t(sala), p).has_value();
    const auto n = std::count_if(v.begin(), v.end(), [&](const Imagen& x) { return hay[std::size_t(x.pag)]; });
    ImGui::TextColored(estilo::kApagado, "Texturas de la sala %d (%d)", sala, int(n));
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", "Las que el juego tiene cargadas en esa sala, con las puertas delante.\nLas demás del mapa saldrían cambiadas al jugar, por eso no se ofrecen.");
    const float lado = 56 * std::max(1.0f, escalaUi), alto = std::clamp(ImGui::GetWindowHeight() * 0.38f, lado * 2.2f, lado * 5.2f);
    ImGui::BeginChild("##galeria", ImVec2(0, alto));
    const int col = std::max(1, int(ImGui::GetContentRegionAvail().x / lado));
    const float paso = std::floor(ImGui::GetContentRegionAvail().x / float(col));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 ini = ImGui::GetCursorScreenPos();
    const ImGuiID zona = ImGui::GetID("cursor_galeria");
    int k = 0;
    for (std::size_t i = 0; i < v.size(); ++i) {
      const auto& x = v[i];
      if (!hay[std::size_t(x.pag)]) continue;
      const ImVec2 a(ini.x + paso * float(k % col), ini.y + lado * float(k / col)), b(a.x + paso, a.y + lado);
      ++k;
      ImGui::SetCursorScreenPos(a);
      ImGui::PushID(int(i));
      if (ImGui::InvisibleButton("##dibujo", ImVec2(paso, lado))) pulsada = &x;
      const bool encima_ = ImGui::IsItemHovered(), elegida = mismoDibujo(x, actual);
      ImGui::PopID();
      if (!ImGui::IsRectVisible(a, b) && !elegida) continue;
      const ImVec2 org(ImGui::GetCurrentWindow()->DC.CursorStartPos);
      if (elegida) estilo::cursor(dl, zona, org, a.x - org.x, a.y - org.y, b.x - org.x, b.y - org.y);
      else if (encima_) estilo::resalte(dl, a, b, estilo::kResalteSuave);

      const float pw = float(std::max(1.0, x.mw)), ph = float(std::max(1.0, x.mh)), m = 4, k1 = std::min((paso - 2 * m) / pw, (lado - 2 * m) / ph), w = std::max(5.0f, pw * k1), h = std::max(5.0f, ph * k1);
      const ImVec2 c((a.x + b.x) / 2, (a.y + b.y) / 2);
      auto uv = [&](double s, double t) {
        double p, q;
        aPagina(x.orient, s, t, p, q);
        return ImVec2(float((gal.sitio[i][0] + p * x.w) / gal.w), float((gal.sitio[i][1] + q * x.h) / gal.h));
      };
      dl->AddImageQuad(ImTextureID(std::uintptr_t(gal.tex)), ImVec2(c.x - w / 2, c.y - h / 2), ImVec2(c.x + w / 2, c.y - h / 2), ImVec2(c.x + w / 2, c.y + h / 2), ImVec2(c.x - w / 2, c.y + h / 2),
                       uv(0, 0), uv(1, 0), uv(1, 1), uv(0, 1));
      if (encima_) ImGui::SetTooltip("%s%.0f de ancho por %.0f de alto en el mapa%s", x.puerta ? "Puerta: " : x.modelo.empty() ? "" : "De un objeto: ", x.mw, x.mh, x.agujeros ? "\nTiene partes transparentes" : "");
    }
    ImGui::SetCursorScreenPos(ImVec2(ini.x, ini.y + lado * float((k + col - 1) / col)));
    ImGui::Dummy(ImVec2(1, 1));
    ImGui::EndChild();
    if (!n) nota(estilo::kMuyApagado, "En esta sala no hay ninguna que se pueda poner.");
    if (ImGui::Button(cogiendo ? "Haz clic en el mapa...  (Esc)" : "Coger una del mapa", ImVec2(-1, 0))) cogiendo = !cogiendo;
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", "Pulsa aquí y luego en cualquier puerta, pared u objeto\ndel mapa para usar su textura.");
    return pulsada;
  }
  bool anadirMuro(const double p[3], const double q[3], bool caja) {
    const bool habiaCambios = copia.cambios;
    if (tipoNuevo() == 2 && pielNueva.w == 0) { avisar("Elige antes una textura en el panel."); return false; }
    antesDeCambiar();
    Muro w = muroEntre(p, q, caja, altoMuro, giroCaja);
    w.negro = tipoNuevo() == 1; w.fundido = fundidoMuro;
    if (tipoNuevo() == 2) { w.textura = true; w.piel = pielNueva; ajustarVeces(w); }
    if (!colocarMuro(-1, w)) { pilaDeshacer.pop_back(); copia.cambios = habiaCambios; ponerTitulo(); return false; }
    sel = {Seleccion::Muro, int(mapa.geo.muros.size()) - 1};
    return true;
  }

  bool puntoMuro(double px, double py, double hit[3], int& sala) {
    if (!sueloBajoRaton(px, py, hit, sala)) return false;
    double ys = 0; int s = -1;
    if (sueloBajo(mapa, hit[0], -hit[1], hit[2], ys, s, 10)) { hit[1] = -ys; sala = s; }
    for (const auto& w : mapa.geo.muros)
      for (const auto* p : {w.a, w.b})
        if (!w.caja && std::hypot(p[0] - hit[0], p[2] - hit[2]) < 60 && std::fabs(-p[1] - hit[1]) < 100) { hit[0] = p[0]; hit[1] = -p[1]; hit[2] = p[2]; return true; }
    return true;
  }
  void estadoCaras(const std::vector<std::int32_t>& caras, EstadoCara e) {
    if (caras.empty() || !copia.abierta || !copia.binPropio) return;
    const Geo antes = mapa.geo;
    const bool habiaCambios = copia.cambios;
    antesDeCambiar();
    ponerEstadoCaras(mapa, caras, e);
    if (mapa.geo == antes) {
      pilaDeshacer.pop_back(); copia.cambios = habiaCambios; ponerTitulo();
      avisar(e == EstadoCara::Solida ? "Esas caras ya chocan (o no se ven): nada que cambiar." : "Esas caras ya están así.");
      return;
    }
    rehacerSalas(mapa);
    gpu.subirMapa(mapa);
    caraEncima = -1;
  }
  void estadoElegidas(EstadoCara e) { estadoCaras({carasSel.begin(), carasSel.end()}, e); }

  bool caraALaVista(const TriSel& t) const {
    if (t.dibujado || t.cara < 0) return true;
    const auto& c = mapa.caras[std::size_t(t.cara)];
    return mapa.geo.caras.count(c.clave()) ? capas.cambios : capas.invisibles && c.choca;
  }
  std::int32_t elegirCara(double px, double py) {
    double o[3], d[3];
    cam.rayo(px - VX, py - VY, VW, VH, o, d);
    double mejor = 1e30;
    std::int32_t c = -1;
    for (const auto& t : mapa.triSel) {
      if (t.dueno < 0 || t.cara < 0 || !salaVisible(t.dueno) || !caraALaVista(t)) continue;
      const double h = rayoTri(o, d, t.a, t.b, t.c);
      if (h > 0 && h < mejor) { mejor = h; c = t.cara; }
    }
    return c;
  }
  void bajoRatonPiezas(double px, double py) {
    const std::int32_t c = elegirCara(px, py);
    if (c == caraEncima && alcance == alcanceEncima) return;
    caraEncima = c; alcanceEncima = alcance;
    carasEncima = expandir(mapa, c, alcance);
  }
  void clicPiezas(double px, double py, bool sumar) {
    const auto grupo = expandir(mapa, elegirCara(px, py), alcance);
    if (!sumar) { carasSel = {grupo.begin(), grupo.end()}; return; }
    const bool todas = std::all_of(grupo.begin(), grupo.end(), [&](std::int32_t c) { return carasSel.count(c) != 0; });
    for (const auto c : grupo) { if (todas) carasSel.erase(c); else carasSel.insert(c); }
  }

  void posicionSeleccion(const std::int32_t p[3]) {
    if (sel.tipo == Seleccion::SalidaLinea) { std::memcpy(copia.salidas[std::size_t(sel.indice)].p, p, 12); return; }
    if (sel.tipo != Seleccion::Objeto) return;
    double ys = 0; int sala = -1;
    if (!sueloBajo(mapa, p[0], p[1], p[2], ys, sala, 120)) sala = -1;
    moverObjeto(std::size_t(sel.indice), p, sala);
  }

  void quitarDecorado(int i, bool quitar) {
    auto& o = mapa.objetos[std::size_t(i)];
    const Objeto* d = delDisco(i);
    if (!esDecorado(o) || o.quitado == quitar || !d) return;
    antesDeCambiar();
    o.quitado = quitar;
    if (quitar) o.salas.clear();
    else {
      double ys = 0; int s = -1;
      o.salas = d->salas;
      if (std::memcmp(o.pos, d->pos, sizeof o.pos) != 0 && sueloBajo(mapa, o.pos[0], o.pos[1], o.pos[2], ys, s) && std::find(o.salas.begin(), o.salas.end(), std::uint16_t(s)) == o.salas.end())
        o.salas = {std::uint16_t(s)};
    }
    juntar(mapa);
    gpu.subirMapa(mapa);
  }

  void decoradoDelDisco(int i) {
    const Objeto* d = delDisco(i);
    if (!d || !decoradoCambiado(mapa.objetos[std::size_t(i)], *d)) return;
    antesDeCambiar();
    auto& o = mapa.objetos[std::size_t(i)];
    std::memcpy(o.pos, d->pos, sizeof o.pos); std::memcpy(o.giro, d->giro, sizeof o.giro);
    o.salas = d->salas; o.quitado = false;
    rehacerObjeto(mapa, std::size_t(i));
    gpu.subirMapa(mapa);
  }

  void sueloSel(std::int32_t p[3]) const {
    if (sel.tipo == Seleccion::Muro) {
      const auto& w = mapa.geo.muros[std::size_t(sel.indice)];
      for (int k = 0; k < 3; ++k) p[k] = k == 1 ? std::min(w.a[1], w.b[1]) : (w.a[k] + w.b[k]) / 2;
    } else if (sel.tipo == Seleccion::SalidaLinea) {
      const auto& q = copia.salidas[std::size_t(sel.indice)];
      p[0] = q.p[0]; p[1] = q.p[1] - kAlturaPie; p[2] = q.p[2];
    } else {
      const auto& o = mapa.objetos[std::size_t(sel.indice)];
      p[0] = o.pos[0]; p[1] = o.pos[1] - alturaSobreSuelo(o); p[2] = o.pos[2];
    }
  }
  int miraSel() const {
    if (sel.tipo == Seleccion::SalidaLinea) {
      const int r = copia.salidas[std::size_t(sel.indice)].rumbo;
      if (r >= 0) return r;
      std::int32_t p[3]; sueloSel(p);
      return miraDespejada(mapa, p, false);
    }
    if (sel.tipo == Seleccion::Muro) {
      const auto& w = mapa.geo.muros[std::size_t(sel.indice)];
      return w.caja ? w.giro : anguloJuego(std::atan2(double(w.b[0] - w.a[0]), double(w.b[2] - w.a[2])));
    }
    return miraDe(mapa.objetos[std::size_t(sel.indice)]);
  }
  void tomarGiro() {
    mira0 = miraSel();
    if (sel.tipo == Seleccion::Objeto) std::memcpy(giro0, mapa.objetos[std::size_t(sel.indice)].giro, sizeof giro0);
    if (sel.tipo == Seleccion::Muro) muro0 = mapa.geo.muros[std::size_t(sel.indice)];
  }

  bool ponerMira(int a) {
    a &= 4095;
    if (sel.tipo == Seleccion::SalidaLinea) { copia.salidas[std::size_t(sel.indice)].rumbo = a; return true; }
    if (sel.tipo == Seleccion::Muro) {
      Muro w = muro0;
      if (w.caja) w.giro = a;
      else {
        const double r = radianes(a), l = std::hypot(double(w.b[0] - w.a[0]), double(w.b[2] - w.a[2])) / 2, cx = (w.a[0] + w.b[0]) / 2.0, cz = (w.a[2] + w.b[2]) / 2.0;
        w.a[0] = std::int32_t(std::lround(cx - std::sin(r) * l)); w.a[2] = std::int32_t(std::lround(cz - std::cos(r) * l));
        w.b[0] = std::int32_t(std::lround(cx + std::sin(r) * l)); w.b[2] = std::int32_t(std::lround(cz + std::cos(r) * l));
      }
      return colocarMuro(sel.indice, w);
    }
    auto& o = mapa.objetos[std::size_t(sel.indice)];
    std::memcpy(o.giro, giro0, sizeof giro0);
    if (esDecorado(o)) girarEnY(o, a - mira0); else ponerRumbo(o, a - (esCaja(o) ? 2048 : 0));
    rehacerObjeto(mapa, std::size_t(sel.indice));
    gpu.subirMapa(mapa);
    return true;
  }
  void mirarHacia(int a) {
    if (!selGirable()) return;
    const bool habiaCambios = copia.cambios;
    antesDeCambiar();
    tomarGiro();
    if (!ponerMira(a)) { pilaDeshacer.pop_back(); copia.cambios = habiaCambios; ponerTitulo(); }
  }
  void girarSeleccion(int paso) { if (selGirable()) mirarHacia(miraSel() + paso); }
  void girarADespejado() {
    if (!selGirable()) return;
    std::int32_t p[3]; sueloSel(p);
    const bool caja = sel.tipo == Seleccion::Objeto && esCaja(mapa.objetos[std::size_t(sel.indice)]);
    mirarHacia(miraDespejada(mapa, p, caja, sel.tipo == Seleccion::Objeto ? sel.indice : -1));
  }

  bool flechaSel(double base[3], int& mira, double& largo) const {
    if (!selGirable() || herr != Herramienta::Elegir) return false;
    std::int32_t p[3]; sueloSel(p);
    base[0] = p[0]; base[1] = -double(p[1]) - 4; base[2] = p[2];
    mira = miraSel();
    largo = 160 * escalaMarcador(base);
    if (sel.tipo == Seleccion::Muro) { const auto& w = mapa.geo.muros[std::size_t(sel.indice)]; largo = std::max(largo, std::hypot(double(w.b[0] - w.a[0]), double(w.b[2] - w.a[2])) / 2 + 60); }
    if (sel.tipo == Seleccion::Objeto) {
      const auto& o = mapa.objetos[std::size_t(sel.indice)];
      if (o.conModelo) largo = std::max(largo, std::min(1200.0, std::hypot(double(o.caja[3] - o.caja[0]), double(o.caja[5] - o.caja[2])) / 2 + 60));
    }
    return true;
  }
  bool enTirador(double px, double py) const {
    double b[3], l, sx, sy; int a = 0;
    if (!flechaSel(b, a, l)) return false;
    const double q[3] = {b[0] + std::sin(radianes(a)) * l, b[1], b[2] + std::cos(radianes(a)) * l};
    return cam.proyectar(q, VW, VH, sx, sy) && std::hypot(sx + VX - px, sy + VY - py) < 14 * std::max(1.0f, escalaUi);
  }

  bool haciaRaton(double px, double py, const double base[3], bool ctrl, int& a) const {
    double o[3], d[3];
    cam.rayo(px - VX, py - VY, VW, VH, o, d);
    double t = std::fabs(d[1]) > 1e-6 ? (base[1] - o[1]) / d[1] : -1;
    if (t <= 0 || t > 1e6) t = 1e6;
    const double x = o[0] + d[0] * t - base[0], z = o[2] + d[2] * t - base[2];
    if (std::hypot(x, z) < 15) return false;
    a = anguloJuego(std::atan2(x, z));
    if (ctrl) a = (a + 256) / 512 * 512 & 4095;
    return true;
  }

  bool pulsarPoner(double px, double py) {
    if (!sueloBajoRaton(px, py, puntoApunte, salaApunte)) return false;
    std::memcpy(fantasma, puntoApunte, sizeof fantasma);
    miraApunte = miraNueva();
    apuntando = true; apunteMovido = false;
    arrastreDesde[0] = px; arrastreDesde[1] = py;
    return true;
  }
  void moverGesto(double px, double py, bool ctrl) {
    if (apuntando) {
      if (!apunteMovido && std::hypot(px - arrastreDesde[0], py - arrastreDesde[1]) < 6) return;
      apunteMovido = true;
      haciaRaton(px, py, puntoApunte, ctrl, miraApunte);
    } else if (girando) {
      double b[3], l; int a = 0;
      if (!flechaSel(b, a, l)) { girando = false; return; }
      if (!haciaRaton(px, py, b, ctrl, a) || a == miraSel()) return;
      if (!giroGuardado) { tomarGiro(); antesDeCambiar(); giroGuardado = true; }
      ponerMira(a);
    }
  }
  void soltarGesto(bool otra) {
    girando = false;
    if (!apuntando) return;
    apuntando = false;
    anadir(herr, puntoApunte, salaApunte, miraApunte);
    if (!otra) ponerHerramienta(Herramienta::Elegir);
  }

  int miraNueva() {
    if (apuntando) return miraApunte;
    if (giroFijo) return giroNuevo;
    const std::int32_t p[3] = {std::int32_t(std::lround(fantasma[0])), std::int32_t(std::lround(-fantasma[1])), std::int32_t(std::lround(fantasma[2]))};
    if (herrAuto != herr || std::memcmp(p, puntoAuto, sizeof p) != 0) { miraAuto = miraDespejada(mapa, p, herr == Herramienta::Caja); herrAuto = herr; std::memcpy(puntoAuto, p, sizeof p); }
    return miraAuto;
  }
  std::int32_t puntoAuto[3]{};
  int miraAuto = 0;
  Herramienta herrAuto = Herramienta::Elegir;

  void girarNuevo(int paso) {
    if (herr == Herramienta::CajaMuro) { giroCaja = (giroCaja + paso) & 4095; return; }
    if (apuntando) { miraApunte = (miraApunte + paso) & 4095; apunteMovido = true; return; }
    giroNuevo = (miraNueva() + paso) & 4095;
    giroFijo = true;
  }

  std::string pegaDeMirar(bool salida, bool caja, const std::int32_t suelo[3], int mira, int menos = -1) const {
    char t[96] = "";
    if (salida) {
      const double d = paredDelante(mapa, suelo, mira);
      if (d < kParedCerca) std::snprintf(t, sizeof t, "pared a %.0f", d);
    } else if (caja) {
      const auto l = ladosLibres(mapa, suelo, mira, menos);
      const int n = int(std::count(l.begin(), l.end(), true));
      if (!n) return "no se puede llegar a ella";
      if (!l[0]) return "el frente da a la pared";
    }
    return t;
  }
  void borrarSeleccion() {
    if (herr == Herramienta::Piezas) { estadoElegidas(EstadoCara::Quitada); return; }
    if (!selEditable()) return;
    if (sel.tipo == Seleccion::Objeto && esDecorado(mapa.objetos[std::size_t(sel.indice)])) { quitarDecorado(sel.indice, true); return; }
    antesDeCambiar();
    if (sel.tipo == Seleccion::SalidaLinea) copia.salidas.erase(copia.salidas.begin() + sel.indice);
    else if (sel.tipo == Seleccion::Muro) {
      const bool seVe = mapa.geo.muros[std::size_t(sel.indice)].seVe();
      mapa.geo.muros.erase(mapa.geo.muros.begin() + sel.indice);
      if (seVe) redibujarSalas();
    }
    else {
      std::vector<bool> fuera(mapa.objetos.size(), false);
      fuera[std::size_t(sel.indice)] = true;
      quitarObjetos(mapa, fuera);
      gpu.subirMapa(mapa);
    }
    sel = {};
  }

  void anadir(Herramienta h, const double hit[3], int sala, int mira = -1) {
    const std::int32_t x = std::int32_t(std::lround(hit[0])), ySuelo = std::int32_t(std::lround(-hit[1])), z = std::int32_t(std::lround(hit[2]));
    if (h == Herramienta::Salida) {
      antesDeCambiar();
      Salida s;
      s.p[0] = x; s.p[1] = ySuelo + kAlturaPie; s.p[2] = z;
      s.rumbo = mira < 0 ? -1 : mira & 4095;
      copia.salidas.push_back(s);
      sel = {Seleccion::SalidaLinea, int(copia.salidas.size() - 1)};
      return;
    }
    if (!copia.binPropio) { avisar("El .BIN de este mapa no tiene la forma que el editor sabe reescribir (ver el registro)."); return; }
    const bool caja = h == Herramienta::Caja;
    const std::uint32_t id = caja ? 0x48 : 0x47;
    const int faltaban = planificarZonas(mapa).faltan;
    const bool habiaCambios = copia.cambios;
    antesDeCambiar();
    const int clase = caja ? asegurarClase(mapa, 0x48, "WEPCRATE.TMD", "WEPCRATX.TMD") : asegurarClase(mapa, 0x47, "ZCRATE.TMD", "");
    if (clase < 0) { pilaDeshacer.pop_back(); avisar("Este .BIN no admite clases nuevas."); return; }
    Objeto o;
    plantillaObjeto(mapa, id, o.palabras);
    o.palabras[0] = std::uint32_t(clase);
    o.palabras[0x24 / 4] = caja ? contenidoCaja : (h == Herramienta::Chaleco ? 0x4000u : contenidoArma);
    o.palabras[0x30 / 4] = 0xffffffffu;
    o.pos[0] = x; o.pos[1] = ySuelo + alturaSobreSuelo(h); o.pos[2] = z;
    if (sala >= 0) o.salas = {std::uint16_t(sala)};
    ponerClase(mapa, o);
    ponerRumbo(o, mira < 0 ? 0 : mira - (caja ? 2048 : 0));
    o.indice = int(sitioNuevo(mapa));
    categorizar(mapa, o);
    const int n = insertarObjeto(mapa, o, sitioNuevo(mapa));
    if (!cabenZonas(faltaban)) {
      ponerEstado(std::move(pilaDeshacer.back()));
      pilaDeshacer.pop_back();
      copia.cambios = habiaCambios;
      ponerTitulo();
      return;
    }
    gpu.subirMapa(mapa);
    sel = {Seleccion::Objeto, n};
  }

  int limpiar(bool salidas, bool cajas, bool armas) {
    if (!copia.abierta) return 0;
    std::vector<bool> fuera(mapa.objetos.size(), false);
    int nCajas = 0, nArmas = 0;
    if (copia.binPropio)
      for (std::size_t k = 0; k < mapa.objetos.size(); ++k) {
        const auto c = mapa.objetos[k].cat;
        if (cajas && c == Categoria::CajaArmas) { fuera[k] = true; ++nCajas; }
        if (armas && c == Categoria::ArmaSuelta) { fuera[k] = true; ++nArmas; }
      }
    const int nSalidas = salidas ? int(copia.salidas.size()) : 0, total = nSalidas + nCajas + nArmas;
    if (!total) return 0;
    antesDeCambiar();
    girando = apuntando = arrastrando = false;
    sel = {}; encima = {};
    if (salidas) copia.salidas.clear();
    if (nCajas + nArmas) { quitarObjetos(mapa, fuera); gpu.subirMapa(mapa); }
    std::string que;
    auto di = [&](int n, const char* uno, const char* varios) { if (n) que += (que.empty() ? "" : ", ") + std::to_string(n) + (n == 1 ? uno : varios); };
    di(nSalidas, " salida", " salidas");
    di(nCajas, " caja", " cajas");
    di(nArmas, " arma o chaleco", " armas o chalecos");
    avisar("Quitado: " + que + ". Ctrl+Z lo devuelve.");
    return total;
  }
  void pedirLimpiar() { verLimpiar = true; limpiarAbierta = ImGui::GetTime(); quitarSalidas = quitarCajas = quitarArmas = true; }

  void recuperarOriginales() {
    antesDeCambiar();
    leerObjetos(mapa, mapa.bin);
    juntar(mapa);
    gpu.subirMapa(mapa);
    sel = {};
  }
  void salidasDeReferencia(std::size_t n) {
    std::int32_t ini[3] = {0, 0, 0};
    if (mapa.jugador >= 0 && mapa.jugador < int(mapa.objetos.size())) std::memcpy(ini, mapa.objetos[std::size_t(mapa.jugador)].pos, sizeof ini);
    auto v = salidasRepartidas(copia.codigo, ini, n);
    if (v.empty())
      for (const auto& o : mapa.objetos) {
        double y = 0; int sala = -1;
        if ((o.cat != Categoria::Salida && o.cat != Categoria::Reaparicion) || v.size() >= n || !sueloBajo(mapa, o.pos[0], o.pos[1], o.pos[2], y, sala, 200)) continue;
        Salida q; q.p[0] = o.pos[0]; q.p[1] = std::int32_t(std::lround(y)) + kAlturaPie; q.p[2] = o.pos[2]; q.rumbo = -1; v.push_back(q);
      }
    if (v.empty()) { avisar("Esta arena no tiene salidas comprobadas."); return; }
    antesDeCambiar();
    copia.salidas = std::move(v);
    sel = {};
  }

  void listar() {
    mapas.clear();
    for (const auto& r : listarMapas(*disco)) {
      EntradaMapa e;
      e.ruta = r;
      e.codigo = fs::path(r).stem().string();
      e.nombre = nombreMapa(e.codigo);
      e.tipo = tipoPorNombre(r, e.codigo, -1);
      mapas.push_back(e);
    }
    logf("disco: %zu mapas (FOG/ y FOG2/)\n", mapas.size());
  }

  bool abrir(int i, bool vistaInicial = true) {
    if (i < 0 || i >= int(mapas.size())) return false;
    std::string err;
    Mapa nuevo;
    const auto t0 = std::chrono::steady_clock::now();
    if (!cargarMapa(*disco, mapas[std::size_t(i)].ruta, nuevo, err)) {
      avisar("No se pudo abrir " + mapas[std::size_t(i)].codigo + ": " + err);
      return false;
    }
    mapa = std::move(nuevo);
    mapaActual = i;
    copia = {};
    pilaDeshacer.clear(); pilaRehacer.clear();
    ponerHerramienta(Herramienta::Elegir); arrastrando = false;
    pielNueva = {}; salaGaleria = -1;
    gpu.subirMapa(mapa);
    sel = {}; encima = {};
    salaOculta.assign(mapa.salas.size(), false);
    soloSeleccion = false;
    if (vistaInicial) cam.vistaGeneral(mapa.mn, mapa.mx, false);
    cam.velocidad = std::clamp(double(std::max(mapa.mx[0] - mapa.mn[0], mapa.mx[2] - mapa.mn[2])) * 0.12, 1500.0, 12000.0);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    logf("abierto %s en %.0f ms\n", mapa.ruta.c_str(), ms);
    ponerTitulo();
    if (!mapa.errorObjetos.empty()) avisar("Objetos del .BIN no leídos: " + mapa.errorObjetos);
    return true;
  }

  void avisar(const std::string& s) {
    aviso = s;
    avisoT = ImGui::GetTime();
    logf("aviso: %s\n", s.c_str());
  }

  Seleccion elegir(double px, double py, double* dist = nullptr) {
    double o[3], d[3];
    cam.rayo(px - VX, py - VY, VW, VH, o, d);
    double mejor = 1e30;
    Seleccion r;
    for (const auto& t : mapa.triSel) {
      if (!t.dibujado || !visibleDueno(t.dueno)) continue;
      const double h = rayoTri(o, d, t.a, t.b, t.c);
      if (h > 0 && h < mejor) {
        mejor = h;
        r = t.dueno >= 0 ? Seleccion{Seleccion::Sala, t.dueno} : Seleccion{Seleccion::Objeto, -1 - t.dueno};
      }
    }
    if (capas.marcadores)
      for (const auto& ob : mapa.objetos) {
        if (!objetoVisible(ob) || !conMarcador(ob)) continue;
        double c[3], rad;
        marcadorCabeza(ob, c, rad);
        const double h = rayoEsfera(o, d, c, rad * 1.4);
        if (h > 0 && h < mejor + rad * 2) { if (h < mejor || r.tipo != Seleccion::Objeto) { mejor = std::min(mejor, h); r = {Seleccion::Objeto, ob.indice}; } }
      }
    if (copia.abierta && capas.marcadores)
      for (std::size_t i = 0; i < copia.salidas.size(); ++i) {
        double c[3], rad;
        marcadorSalida(copia.salidas[i], c, rad);
        const double h = rayoEsfera(o, d, c, rad * 1.4);
        if (h > 0 && h < mejor + rad * 2) { mejor = std::min(mejor, h); r = {Seleccion::SalidaLinea, int(i)}; }
      }
    if (copia.abierta)
      for (std::size_t i = 0; i < mapa.geo.muros.size(); ++i) {
        if (!salaVisible(mapa.geo.muros[i].sala) || !(capas.cambios || mapa.geo.muros[i].seVe())) continue;
        for (const auto& c : carasMuro(mapa.geo.muros[i])) {
          float v[4][3];
          for (int q = 0; q < 4; ++q) for (int k = 0; k < 3; ++k) v[q][k] = c.v[q][k];
          for (const double h : {rayoTri(o, d, v[0], v[1], v[2]), c.nv == 4 ? rayoTri(o, d, v[1], v[3], v[2]) : -1.0})
            if (h > 0 && h < mejor) { mejor = h; r = {Seleccion::Muro, int(i)}; }
        }
      }
    if (dist) *dist = mejor;
    return r;
  }

  void marcadorSalida(const Salida& s, double c[3], double& rad) const {
    const double base[3] = {double(s.p[0]), -double(s.p[1] - kAlturaPie), double(s.p[2])};
    const double k = escalaMarcador(base);
    c[0] = base[0]; c[1] = base[1] - 190.0 * k; c[2] = base[2];
    rad = 34.0 * k;
  }

  static bool conMarcador(const Objeto& o) {
    return o.quitado || !o.conModelo || o.cat == Categoria::Salida || o.cat == Categoria::Reaparicion || o.cat == Categoria::CajaArmas || o.cat == Categoria::ArmaSuelta;
  }

  bool ocultoPorCopia(const Objeto& o) const { return copia.abierta && !capas.delJuego && fueraMultijugador(mapa, o); }
  int cuantosFuera() const {
    return int(std::count_if(mapa.objetos.begin(), mapa.objetos.end(), [&](const Objeto& o) { return fueraMultijugador(mapa, o); }));
  }

  void soltarOcultos() {
    if (sel.tipo == Seleccion::Objeto && sel.indice < int(mapa.objetos.size()) && ocultoPorCopia(mapa.objetos[std::size_t(sel.indice)])) sel = {};
    encima = {};
  }
  bool objetoVisible(const Objeto& o) const {
    if (ocultoPorCopia(o)) return false;
    if (!capas.objetos || !capas.categoria[int(o.cat)] || (o.quitado && !capas.cambios)) return false;
    if (soloSeleccion && !(sel.tipo == Seleccion::Objeto && sel.indice == o.indice)) {
      if (sel.tipo == Seleccion::Sala) return std::find(o.salas.begin(), o.salas.end(), std::uint16_t(sel.indice)) != o.salas.end();
      return false;
    }
    return true;
  }
  bool salaVisible(int i) const {
    if (!capas.salas || salaOculta[std::size_t(i)]) return false;
    if (soloSeleccion) return sel.tipo == Seleccion::Sala && sel.indice == i;
    return true;
  }
  bool visibleDueno(std::int32_t d) const {
    return d >= 0 ? salaVisible(d) : objetoVisible(mapa.objetos[std::size_t(-1 - d)]);
  }

  double escalaMarcador(const double p[3]) const {
    const double dx = p[0] - cam.pos[0], dy = p[1] - cam.pos[1], dz = p[2] - cam.pos[2];
    return std::max(1.0, std::sqrt(dx * dx + dy * dy + dz * dz) / 3500.0);
  }

  void marcadorCabeza(const Objeto& o, double c[3], double& rad) const {
    const double base[3] = {o.mx(), o.my(), o.mz()};
    const double s = escalaMarcador(base);
    const bool grande = o.cat == Categoria::Salida || o.cat == Categoria::Reaparicion;
    const double alto = (grande ? 190.0 : 120.0) * s;
    c[0] = base[0]; c[1] = base[1] - alto; c[2] = base[2];
    rad = (grande ? 34.0 : 24.0) * s;
  }

  bool cajaSeleccion(float out[6]) const {
    if (sel.tipo == Seleccion::SalidaLinea && sel.indice >= 0 && sel.indice < int(copia.salidas.size())) {
      const auto& s = copia.salidas[std::size_t(sel.indice)];
      const float x = float(s.p[0]), y = float(-(s.p[1] - kAlturaPie)), z = float(s.p[2]);
      out[0] = x - 320.f; out[3] = x + 320.f; out[2] = z - 320.f; out[5] = z + 320.f; out[1] = y - 260.f; out[4] = y + 20.f;
      return true;
    }
    if (herr == Herramienta::Piezas && !carasSel.empty()) {
      out[0] = out[1] = out[2] = 1e9f; out[3] = out[4] = out[5] = -1e9f;
      for (const auto i : carasSel) { const auto& c = mapa.caras[std::size_t(i)]; for (int k = 0; k < c.n; ++k) ampliar(out, c.v[k][0], c.v[k][1], c.v[k][2]); }
      return true;
    }
    if (sel.tipo == Seleccion::Muro && sel.indice >= 0 && sel.indice < int(mapa.geo.muros.size())) {
      const auto& w = mapa.geo.muros[std::size_t(sel.indice)];
      out[0] = out[1] = out[2] = 1e9f; out[3] = out[4] = out[5] = -1e9f;
      for (const auto* p : {w.a, w.b}) { ampliar(out, float(p[0]), float(-p[1]), float(p[2])); ampliar(out, float(p[0]), float(-p[1] - w.alto), float(p[2])); }
      if (w.giro) for (const auto& c : carasMuro(w)) for (const auto& v : c.v) ampliar(out, v[0], v[1], v[2]);
      return true;
    }
    if (sel.tipo == Seleccion::Sala && sel.indice >= 0) { std::memcpy(out, mapa.salas[std::size_t(sel.indice)].caja, sizeof(float) * 6); return true; }
    if (sel.tipo == Seleccion::Objeto && sel.indice >= 0) {
      const auto& o = mapa.objetos[std::size_t(sel.indice)];
      std::memcpy(out, o.caja, sizeof(float) * 6);
      if (!o.conModelo) {
        out[0] = o.mx() - 320.f; out[3] = o.mx() + 320.f; out[2] = o.mz() - 320.f; out[5] = o.mz() + 320.f;
        out[1] = o.my() - 260.f; out[4] = o.my() + 20.f;
      }
      return true;
    }
    return false;
  }
  void encuadrar() {
    float c[6];
    if (cajaSeleccion(c)) cam.encuadrar(c);
    else cam.vistaGeneral(mapa.mn, mapa.mx, true);
  }

  Vista* vista(const std::string& codigo) {
    if (codigo.rfind("ARENA", 0) != 0) return nullptr;
    auto it = vistas.find(codigo);
    if (it != vistas.end()) return it->second.tex ? &it->second : nullptr;
    Vista& v = vistas[codigo];
    for (const fs::path& base : {dirExe / "sala_mapas"}) {
      const fs::path p = base / (codigo + ".bmp");
      std::vector<unsigned char> foto; pakfs::read(p.string(), foto);
      SDL_Surface* s = foto.empty() ? nullptr : SDL_LoadBMP_RW(SDL_RWFromConstMem(foto.data(), int(foto.size())), 1);
      std::vector<unsigned char> mini;
      if (const int k = std::atoi(codigo.c_str() + 5); !s && k > 20 && !(mini = k == 43 ? mapasSf1b().miniRgba(1) : mapasSf2().miniRgba(k - 20)).empty())
        s = SDL_CreateRGBSurfaceWithFormatFrom(mini.data(), 106, 56, 32, 106 * 4, SDL_PIXELFORMAT_ABGR8888);
      if (!s) continue;
      SDL_Surface* c = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_ABGR8888, 0);
      SDL_FreeSurface(s);
      if (!c) continue;
      glGenTextures(1, &v.tex);
      glBindTexture(GL_TEXTURE_2D, v.tex);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
      glPixelStorei(GL_UNPACK_ROW_LENGTH, c->pitch / 4);
      glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, c->w, c->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, c->pixels);
      glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
      v.w = c->w; v.h = c->h;
      SDL_FreeSurface(c);
      break;
    }
    return v.tex ? &v : nullptr;
  }

  void dibujarMundo() {
    glViewport(0, 0, W, H);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.02f, 0.022f, 0.05f, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glViewport(VX, H - VY - VH, VW, VH);
    glEnable(GL_SCISSOR_TEST);
    glScissor(VX, H - VY - VH, VW, VH);
    glClearColor(0.035f, 0.04f, 0.075f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST);
    if (mapaActual < 0) return;
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    if (!capas.carasTraseras) { glEnable(GL_CULL_FACE); glCullFace(GL_BACK); } else glDisable(GL_CULL_FACE);
    float M[16];
    cam.mvp(double(VW) / std::max(VH, 1), M);
    glUseProgram(gpu.progVram);
    glUniformMatrix4fv(gpu.uMvp, 1, GL_FALSE, M);
    glUniform3f(gpu.uEye, float(cam.pos[0]), float(cam.pos[1]), float(cam.pos[2]));
    glUniform2f(gpu.uFog, capas.niebla ? 6000.f : 0.f, capas.niebla ? 16000.f : 0.f);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, gpu.tex[0]);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, gpu.tex[1]);
    if (capas.alambre) glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);

    auto rangos = [&](int lista, auto&& fn) {
      for (std::size_t i = 0; i < mapa.salas.size(); ++i)
        if (salaVisible(int(i))) fn(lista == 0 ? mapa.salas[i].opaco : mapa.salas[i].semi);
      for (const auto& o : mapa.objetos)
        if (objetoVisible(o)) fn(lista == 0 ? o.opaco : o.semi);
    };

    glUniform1i(gpu.uModo, capas.sinTextura ? 3 : 0);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glBindVertexArray(gpu.vao[0]);
    rangos(0, [&](const Rango& r) { if (r.cuantos) glDrawArrays(GL_TRIANGLES, r.primero, r.cuantos); });

    if (capas.semitransparentes) {
      glUniform1i(gpu.uModo, capas.sinTextura ? 3 : 1);
      glEnable(GL_BLEND);
      glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
      glDepthMask(GL_FALSE);
      glBindVertexArray(gpu.vao[1]);
      rangos(1, [&](const Rango& r) { if (r.cuantos) glDrawArrays(GL_TRIANGLES, r.primero, r.cuantos); });
      glDepthMask(GL_TRUE);
    }
    if (capas.alambre) glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

    auto resaltar = [&](const Seleccion& s, float k) {
      if (s.tipo != Seleccion::Sala && s.tipo != Seleccion::Objeto) return;
      const Rango* rs[2] = {nullptr, nullptr};
      if (s.tipo == Seleccion::Sala) { rs[0] = &mapa.salas[std::size_t(s.indice)].opaco; rs[1] = &mapa.salas[std::size_t(s.indice)].semi; }
      else { rs[0] = &mapa.objetos[std::size_t(s.indice)].opaco; rs[1] = &mapa.objetos[std::size_t(s.indice)].semi; }
      glUniform1i(gpu.uModo, 2);
      glUniform3f(gpu.uResalte, 40 / 255.f * k, 50 / 255.f * k, 90 / 255.f * k);
      glEnable(GL_BLEND);
      glBlendFunc(GL_ONE, GL_ONE);
      glDepthMask(GL_FALSE);
      glEnable(GL_POLYGON_OFFSET_FILL);
      glPolygonOffset(-1, -1);
      for (int l = 0; l < 2; ++l) {
        if (!rs[l] || !rs[l]->cuantos) continue;
        glBindVertexArray(gpu.vao[l]);
        glDrawArrays(GL_TRIANGLES, rs[l]->primero, rs[l]->cuantos);
      }
      glDisable(GL_POLYGON_OFFSET_FILL);
      glDepthMask(GL_TRUE);
    };
    if (encima != sel) resaltar(encima, 0.6f);

    resaltar(sel, 1.3f + 0.3f * float(std::sin(ImGui::GetTime() * 4.0)));

    std::vector<VLiso> lin, tri, suma, velo;
    {
      static const int tr[6] = {0, 1, 2, 1, 3, 2}, borde4[8] = {0, 1, 1, 3, 3, 2, 2, 0}, borde3[6] = {0, 1, 1, 2, 2, 0};
      using Color = std::array<std::uint8_t, 3>;
      auto cara = [&](std::vector<VLiso>& out, const Cara& c, Color k, int a) {
        for (int i = 0; i < (c.n - 2) * 3; ++i) { const float* v = c.v[tr[i]]; out.push_back({v[0], v[1], v[2], k[0], k[1], k[2], std::uint8_t(a)}); }
      };
      auto contorno = [&](const Cara& c, Color k, int a) {
        const int* b = c.n == 4 ? borde4 : borde3;
        for (int i = 0; i < c.n * 2; ++i) { const float* v = c.v[b[i]]; lin.push_back({v[0], v[1], v[2], k[0], k[1], k[2], std::uint8_t(a)}); }
      };
      const bool piezas = herr == Herramienta::Piezas;
      if (copia.abierta && capas.cambios)
        for (const auto& [clave, e] : mapa.geo.caras) {
          const auto it = mapa.indiceCara.find(clave);
          if (it == mapa.indiceCara.end() || !salaVisible(int(clave >> 16))) continue;
          const auto& c = mapa.caras[std::size_t(it->second)];
          const auto k = colorEstado(e);
          if (e == EstadoCara::Atravesable || e == EstadoCara::Solida) { cara(suma, c, k, piezas ? 70 : 34); continue; }
          contorno(c, k, piezas ? 200 : 110);
          if (e == EstadoCara::Invisible || piezas) cara(velo, c, k, e == EstadoCara::Invisible ? 46 : 22);
        }
      if (capas.invisibles)
        for (const auto& c : mapa.caras)
          if (!c.material && c.choca && salaVisible(c.sala) && !mapa.geo.caras.count(c.clave())) {
            cara(velo, c, colorEstado(EstadoCara::Invisible), 40);
            contorno(c, colorEstado(EstadoCara::Invisible), 150);
          }
      if (piezas) {
        const float late = 1.3f + 0.3f * float(std::sin(ImGui::GetTime() * 4.0));
        const Color fuerte{std::uint8_t(40 * late), std::uint8_t(50 * late), std::uint8_t(90 * late)}, suave{24, 30, 54};
        for (const auto i : carasEncima) if (!carasSel.count(i)) cara(suma, mapa.caras[std::size_t(i)], suave, 255);
        for (const auto i : carasSel) cara(suma, mapa.caras[std::size_t(i)], fuerte, 255);
      }
      auto muro = [&](const Muro& w, Color k, int a) {
        for (const auto& s : carasMuro(w)) {
          if (s.detras) continue;
          Cara c;
          c.n = s.nv;
          for (int q = 0; q < 4; ++q) for (int e = 0; e < 3; ++e) c.v[q][e] = s.v[q][e];
          cara(velo, c, k, a); contorno(c, k, std::min(255, a * 3));
        }
      };
      if (copia.abierta)
        for (std::size_t i = 0; i < mapa.geo.muros.size(); ++i) {
          const bool elegido = sel.tipo == Seleccion::Muro && sel.indice == int(i), bajo = encima.tipo == Seleccion::Muro && encima.indice == int(i);
          if (!salaVisible(mapa.geo.muros[i].sala) || !(capas.cambios || mapa.geo.muros[i].seVe())) continue;
          if (mapa.geo.muros[i].seVe()) {
            if (elegido || bajo) muro(mapa.geo.muros[i], {150, 178, 255}, elegido ? 34 : 18);
            continue;
          }
          muro(mapa.geo.muros[i], elegido ? Color{150, 178, 255} : colorEstado(EstadoCara::Invisible), elegido || bajo ? 90 : 56);
        }
      if (hayFantasma && hayPrimero && esMuro(herr)) muro(muroEntre(primero, fantasma, herr == Herramienta::CajaMuro, altoMuro, giroCaja), {150, 178, 255}, 50);
    }

    if (capas.cajasSalas)
      for (std::size_t i = 0; i < mapa.salas.size(); ++i)
        if (salaVisible(int(i))) cajaLineas(lin, mapa.salas[i].caja, 40, 50, 90, 255);

    auto marcador = [&](const double base[3], std::array<std::uint8_t, 3> c, std::uint8_t a, bool grande, bool salida, double rumbo, bool conRumbo) {
      const double s = escalaMarcador(base);
      const double alto = (grande ? 190.0 : 120.0) * s, rad = (grande ? 34.0 : 24.0) * s;
      const float bx = float(base[0]), by = float(base[1]), bz = float(base[2]);
      const float X = bx, Y = float(base[1] - alto), Z = bz, r = float(rad);
      lin.push_back({bx, by, bz, c[0], c[1], c[2], a});
      lin.push_back({X, Y + r, Z, c[0], c[1], c[2], a});
      const float pts[6][3] = {{X + r, Y, Z}, {X - r, Y, Z}, {X, Y - r, Z}, {X, Y + r, Z}, {X, Y, Z + r}, {X, Y, Z - r}};
      static const int caras[8][3] = {{0, 2, 4}, {4, 2, 1}, {1, 2, 5}, {5, 2, 0}, {0, 4, 3}, {4, 1, 3}, {1, 5, 3}, {5, 0, 3}};
      for (int f = 0; f < 8; ++f) {
        const float luz = (f < 4 ? 1.0f : 0.62f) * ((f & 1) ? 0.85f : 1.0f);
        for (int k = 0; k < 3; ++k) {
          const float* p = pts[caras[f][k]];
          tri.push_back({p[0], p[1], p[2], std::uint8_t(c[0] * luz), std::uint8_t(c[1] * luz), std::uint8_t(c[2] * luz), a});
        }
      }
      if (!salida) return;
      const float fy = by - 4;
      if (conRumbo) {
        const float L = float(160 * s), sx = float(std::sin(rumbo)), cz = float(std::cos(rumbo));
        const float px = bx + sx * L, pz = bz + cz * L;
        lin.push_back({bx, fy, bz, c[0], c[1], c[2], a}); lin.push_back({px, fy, pz, c[0], c[1], c[2], a});
        const float ax = -cz, az = sx, w = L * 0.3f;
        lin.push_back({px, fy, pz, c[0], c[1], c[2], a}); lin.push_back({px - sx * w + ax * w, fy, pz - cz * w + az * w, c[0], c[1], c[2], a});
        lin.push_back({px, fy, pz, c[0], c[1], c[2], a}); lin.push_back({px - sx * w - ax * w, fy, pz - cz * w - az * w, c[0], c[1], c[2], a});
      }
      const int n = 24;
      const float rr = float(60 * s);
      for (int k = 0; k < n; ++k) {
        const float a0 = float(k) / n * 6.2831853f, a1 = float(k + 1) / n * 6.2831853f;
        lin.push_back({bx + std::cos(a0) * rr, fy, bz + std::sin(a0) * rr, c[0], c[1], c[2], a});
        lin.push_back({bx + std::cos(a1) * rr, fy, bz + std::sin(a1) * rr, c[0], c[1], c[2], a});
      }
    };

    auto flecha = [&](const double base[3], int mira, double desde, double largo, std::array<std::uint8_t, 3> c, std::uint8_t a, bool punta) {
      const float sx = float(std::sin(radianes(mira))), cz = float(std::cos(radianes(mira))), y = float(base[1]) - 4, L = float(largo), w = std::min(60.0f, L * 0.3f);
      const float x = float(base[0]), z = float(base[2]), px = x + sx * L, pz = z + cz * L;
      auto linea = [&](float x0, float z0, float x1, float z1) { lin.push_back({x0, y, z0, c[0], c[1], c[2], a}); lin.push_back({x1, y, z1, c[0], c[1], c[2], a}); };
      linea(x + sx * float(desde), z + cz * float(desde), px, pz);
      linea(px, pz, px - sx * w - cz * w, pz - cz * w + sx * w);
      linea(px, pz, px - sx * w + cz * w, pz - cz * w - sx * w);
      if (!punta) return;
      const float r = float(13 * escalaMarcador(base));
      const float q[4][2] = {{px + sx * r, pz + cz * r}, {px + cz * r, pz - sx * r}, {px - sx * r, pz - cz * r}, {px - cz * r, pz + sx * r}};
      for (const int k : {0, 1, 2, 0, 2, 3}) tri.push_back({q[k][0], y - 1, q[k][1], c[0], c[1], c[2], a});
    };

    auto lados = [&](const double base[3], const std::int32_t suelo[3], int mira, int menos) {
      const auto l = ladosLibres(mapa, suelo, mira, menos);
      for (int q = 0; q < 4; ++q) {
        const std::array<std::uint8_t, 3> c = l[std::size_t(q)] ? colorChaleco() : colorEstado(EstadoCara::Quitada);
        const double a = radianes(mira + 1024 * q), sx = std::sin(a), cz = std::cos(a), x = base[0] + sx * 84, z = base[2] + cz * 84;
        const float y = float(base[1]) - 5;
        lin.push_back({float(x - cz * 50), y, float(z + sx * 50), c[0], c[1], c[2], 255}); lin.push_back({float(x + cz * 50), y, float(z - sx * 50), c[0], c[1], c[2], 255});
      }
    };
    if (capas.marcadores)
      for (const auto& o : mapa.objetos) {
        if (!objetoVisible(o) || !conMarcador(o)) continue;
        if (o.cat == Categoria::CajaArmas && !(sel.tipo == Seleccion::Objeto && sel.indice == o.indice)) {
          const double b[3] = {o.mx(), o.my(), o.mz()};
          flecha(b, miraDe(o), 70, 150, colorObjeto(o), 150, false);
        }
        const bool elegido = sel.tipo == Seleccion::Objeto && sel.indice == o.indice;
        const bool bajo = encima.tipo == Seleccion::Objeto && encima.indice == o.indice;
        const double base[3] = {o.mx(), o.my(), o.mz()};
        const bool sal = o.cat == Categoria::Salida || o.cat == Categoria::Reaparicion;
        const auto col = o.quitado ? colorEstado(EstadoCara::Quitada) : colorObjeto(o);
        marcador(base, col, elegido || bajo ? 255 : 200, sal, sal, o.rumbo, true);
        if (o.quitado && o.caja[0] <= o.caja[3]) cajaLineas(lin, o.caja, col[0], col[1], col[2], elegido || bajo ? 255 : 130);
      }
    if (copia.abierta && capas.marcadores) {

      for (std::size_t i = 0; i < copia.salidas.size(); ++i) {
        const auto& s = copia.salidas[i];
        const bool elegido = sel.tipo == Seleccion::SalidaLinea && sel.indice == int(i);
        const bool bajo = encima.tipo == Seleccion::SalidaLinea && encima.indice == int(i);
        const double base[3] = {double(s.p[0]), -double(s.p[1] - kAlturaPie), double(s.p[2])};
        marcador(base, colorSalidaLinea(), elegido || bajo ? 255 : 210, true, true, s.rumbo * 2 * kPi / 4096.0, s.rumbo >= 0);
      }

      if (capaComprobadas)
        if (const auto* t = salidasComprobadas(copia.codigo))
          for (const auto& p : *t) {
            const float x = float(p[0]), y = float(-(p[1] - kAlturaPie)) - 3, z = float(p[2]), r = 14;
            lin.push_back({x - r, y, z, 90, 120, 170, 150}); lin.push_back({x + r, y, z, 90, 120, 170, 150});
            lin.push_back({x, y, z - r, 90, 120, 170, 150}); lin.push_back({x, y, z + r, 90, 120, 170, 150});
          }

      if (hayFantasma && esMuro(herr)) {
        const auto c = colorEstado(EstadoCara::Invisible);
        const float x = float(fantasma[0]), y = float(fantasma[1]), z = float(fantasma[2]), r = 40;
        lin.push_back({x, y, z, c[0], c[1], c[2], 255}); lin.push_back({x, y - float(altoMuro), z, c[0], c[1], c[2], 255});
        lin.push_back({x - r, y - 3, z, c[0], c[1], c[2], 255}); lin.push_back({x + r, y - 3, z, c[0], c[1], c[2], 255});
        lin.push_back({x, y - 3, z - r, c[0], c[1], c[2], 255}); lin.push_back({x, y - 3, z + r, c[0], c[1], c[2], 255});
      } else if (hayFantasma && herr != Herramienta::Elegir) {
        const std::array<std::uint8_t, 3> c = herr == Herramienta::Salida ? colorSalidaLinea() : herr == Herramienta::Caja ? colorCaja(contenidoCaja)
                                              : herr == Herramienta::Arma ? (contenidoEspecial(contenidoArma) ? colorEspecial() : colorCategoria(Categoria::ArmaSuelta)) : colorChaleco();
        const double alto = alturaSobreSuelo(herr);
        const double base[3] = {fantasma[0], fantasma[1] - (herr == Herramienta::Salida ? 0 : alto), fantasma[2]};
        const std::uint8_t a = std::uint8_t(150 + 80 * std::sin(ImGui::GetTime() * 6.0));
        marcador(base, c, a, herr == Herramienta::Salida, herr == Herramienta::Salida, 0, false);
        const int mira = miraNueva();
        const std::int32_t p[3] = {std::int32_t(std::lround(fantasma[0])), std::int32_t(std::lround(-fantasma[1])), std::int32_t(std::lround(fantasma[2]))};
        flecha(fantasma, mira, herr == Herramienta::Caja ? 70 : 0, 160 * escalaMarcador(fantasma), c, 255, apuntando);
        if (herr == Herramienta::Caja) lados(fantasma, p, mira, -1);
      }
      if (double b[3], l; !hayFantasma) {
        int a = 0;
        if (flechaSel(b, a, l)) {
          const bool fuerte = girando || sobreTirador;
          const std::array<std::uint8_t, 3> c = fuerte ? std::array<std::uint8_t, 3>{255, 255, 255} : std::array<std::uint8_t, 3>{150, 178, 255};
          const bool automatica = sel.tipo == Seleccion::SalidaLinea && copia.salidas[std::size_t(sel.indice)].rumbo < 0;
          flecha(b, a, 0, l, c, automatica && !fuerte ? 90 : 255, true);
          if (sel.tipo == Seleccion::Objeto && esCaja(mapa.objetos[std::size_t(sel.indice)])) { std::int32_t p[3]; sueloSel(p); lados(b, p, a, sel.indice); }
        }
      }
    }    {
      float cs[6];
      if (cajaSeleccion(cs)) cajaLineas(lin, cs, 150, 178, 255, 255);
    }
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    gpu.liso(tri, GL_TRIANGLES, M);
    glDepthMask(GL_FALSE);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(-1, -1);
    glBlendFunc(GL_ONE, GL_ONE);
    gpu.liso(suma, GL_TRIANGLES, M);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    gpu.liso(velo, GL_TRIANGLES, M);
    glDisable(GL_POLYGON_OFFSET_FILL);

    glDepthFunc(GL_GREATER);
    glDepthMask(GL_FALSE);
    std::vector<VLiso> tenues = lin;
    for (auto& v : tenues) v.a = std::uint8_t(v.a * 0.28f);
    gpu.liso(tenues, GL_LINES, M);
    std::vector<VLiso> tritenue = tri;
    for (auto& v : tritenue) v.a = std::uint8_t(v.a * 0.22f);
    gpu.liso(tritenue, GL_TRIANGLES, M);
    glDepthFunc(GL_LEQUAL);
    gpu.liso(lin, GL_LINES, M);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glBindVertexArray(0);
    glViewport(0, 0, W, H);
  }

  bool sobreTirador = false;

  void rotuloMira(ImDrawList* dl) {
    const bool nuevo = hayFantasma && !esMuro(herr) && herr != Herramienta::Elegir && herr != Herramienta::Piezas;
    double b[3], l = 0; int a = 0;
    std::int32_t p[3]{};
    std::string pega;
    if (nuevo) {
      std::memcpy(b, fantasma, sizeof b);
      a = miraNueva();
      l = 160 * escalaMarcador(b);
      for (int k = 0; k < 3; ++k) p[k] = std::int32_t(std::lround(k == 1 ? -fantasma[k] : fantasma[k]));
      pega = pegaDeMirar(herr == Herramienta::Salida, herr == Herramienta::Caja, p, a);
    } else if (girando && flechaSel(b, a, l)) {
      sueloSel(p);
      pega = pegaDeMirar(sel.tipo == Seleccion::SalidaLinea, sel.tipo == Seleccion::Objeto && esCaja(mapa.objetos[std::size_t(sel.indice)]), p, a, sel.tipo == Seleccion::Objeto ? sel.indice : -1);
    } else return;
    const double q[3] = {b[0] + std::sin(radianes(a)) * l, b[1], b[2] + std::cos(radianes(a)) * l};
    double sx, sy;
    if (!cam.proyectar(q, VW, VH, sx, sy)) return;
    char t[128];
    std::snprintf(t, sizeof t, "%.0f°%s%s", a * 360.0 / 4096.0, pega.empty() ? "" : "  ", pega.c_str());
    const ImVec2 ts = ImGui::CalcTextSize(t);
    const float x = std::clamp(float(sx + VX + 16), float(VX + 4), float(std::max(VX + 4.0, VX + VW - ts.x - 8.0))), y = std::clamp(float(sy + VY + 10), float(VY + 4), float(VY + VH - ts.y - 6));
    dl->AddRectFilled(ImVec2(x - 5, y - 2), ImVec2(x + ts.x + 5, y + ts.y + 2), IM_COL32(8, 10, 24, 200));
    dl->AddText(ImVec2(x, y), pega.empty() ? ImGui::GetColorU32(estilo::kElegido) : IM_COL32(255, 153, 102, 255), t);
  }

  void etiquetas(ImDrawList* dl) {
    if (!capas.etiquetas || !capas.marcadores || mapaActual < 0) return;
    struct E { const Objeto* o; int salida; double sx, sy, z, rad; int prio; };
    std::vector<E> es;
    if (copia.abierta)
      for (std::size_t i = 0; i < copia.salidas.size(); ++i) {
        const bool elegido = sel.tipo == Seleccion::SalidaLinea && sel.indice == int(i);
        const bool bajo = encima.tipo == Seleccion::SalidaLinea && encima.indice == int(i);
        double h[3], rad, sx, sy, z;
        marcadorSalida(copia.salidas[i], h, rad);
        if (!cam.proyectar(h, VW, VH, sx, sy, &z)) continue;
        if (sx < 0 || sy < 0 || sx > VW || sy > VH) continue;
        es.push_back({nullptr, int(i), sx + VX, sy + VY, z, rad, elegido ? 0 : bajo ? 1 : 2});
      }
    for (const auto& o : mapa.objetos) {
      if (!objetoVisible(o) || !conMarcador(o)) continue;
      const bool elegido = sel.tipo == Seleccion::Objeto && sel.indice == o.indice;
      const bool bajo = encima.tipo == Seleccion::Objeto && encima.indice == o.indice;
      const bool importante = o.cat == Categoria::Salida || o.cat == Categoria::Reaparicion || o.cat == Categoria::CajaArmas || o.cat == Categoria::ArmaSuelta;
      double h[3], rad, sx, sy, z;
      marcadorCabeza(o, h, rad);
      if (!cam.proyectar(h, VW, VH, sx, sy, &z)) continue;
      if (sx < 0 || sy < 0 || sx > VW || sy > VH) continue;
      if (!importante && !elegido && !bajo && z > 6000) continue;
      es.push_back({&o, -1, sx + VX, sy + VY, z, rad, elegido ? 0 : bajo ? 1 : 2});
    }
    std::sort(es.begin(), es.end(), [](const E& a, const E& b) { return a.prio != b.prio ? a.prio < b.prio : a.z < b.z; });
    std::vector<ImVec4> puestas;
    for (const auto& e : es) {
      char t[96];
      std::array<std::uint8_t, 3> c{};
      if (e.salida >= 0) { std::snprintf(t, sizeof t, "Salida %d", e.salida + 1); c = colorSalidaLinea(); }
      else {
      const Objeto& o = *e.o;
      c = colorObjeto(o);
      if (o.cat == Categoria::Salida) std::snprintf(t, sizeof t, "Inicio %d", o.indice);
      else if (o.cat == Categoria::Reaparicion) std::snprintf(t, sizeof t, "Reaparición %d", o.indice);
      else if (o.cat == Categoria::ArmaSuelta) std::snprintf(t, sizeof t, "%s", nombreContenido(o.palabras[9], false).c_str());
      else if (o.cat == Categoria::CajaArmas) std::snprintf(t, sizeof t, "Caja: %s", nombreContenido(o.palabras[9], true).c_str());
      else if (o.quitado) { std::snprintf(t, sizeof t, "Quitado: %s", o.modelo.c_str()); c = colorEstado(EstadoCara::Quitada); }
      else if (o.modelo.empty()) std::snprintf(t, sizeof t, "Lógico %02x", o.claseId);
      else std::snprintf(t, sizeof t, "%s", o.modelo.c_str());
      }
      const ImVec2 ts = ImGui::CalcTextSize(t);
      const float px = float(e.sx - ts.x * 0.5), py = float(e.sy - e.rad * VH * 0.9 / std::max(e.z, 1.0) - ts.y - 4);
      const ImVec4 r(px - 4, py - 1, px + ts.x + 4, py + ts.y + 1);
      bool pisa = false;
      for (const auto& q : puestas) pisa |= !(r.z < q.x || r.x > q.z || r.w < q.y || r.y > q.w);
      if (pisa && e.prio == 2) continue;
      puestas.push_back(r);
      if (e.prio < 2) estilo::resalte(dl, ImVec2(r.x, r.y), ImVec2(r.z, r.w));
      dl->AddText(ImVec2(px + 1, py + 1), IM_COL32(0, 0, 0, 170), t);
      dl->AddText(ImVec2(px, py), e.prio < 2 ? ImGui::GetColorU32(estilo::kElegido) : IM_COL32(c[0], c[1], c[2], 225), t);
    }
  }

  void ejes(ImDrawList* dl, ImVec2 centro) {
    double f[3], r[3], u[3];
    cam.base(f, r, u);
    struct E { double v[3]; ImU32 col; const char* n; };
    const E es[3] = {{{1, 0, 0}, IM_COL32(230, 90, 90, 255), "X"}, {{0, -1, 0}, IM_COL32(90, 220, 110, 255), "Y"}, {{0, 0, 1}, IM_COL32(100, 140, 255, 255), "Z"}};
    for (const auto& e : es) {
      const double x = e.v[0] * r[0] + e.v[1] * r[1] + e.v[2] * r[2];
      const double y = e.v[0] * u[0] + e.v[1] * u[1] + e.v[2] * u[2];
      const ImVec2 b(centro.x + float(x) * 30.f, centro.y - float(y) * 30.f);
      dl->AddLine(centro, b, e.col, 2.0f);
      dl->AddText(ImVec2(b.x - 4, b.y - 8), e.col, e.n);
    }
  }

  SDL_Window* ventana = nullptr;
  float panelIzq = 330, panelDer = 360, barra = 0;
  float escalaUi = 1.0f;

  void interfaz() {
    const ImGuiViewport* vp = ImGui::GetMainViewport();

    if (ImGui::BeginMainMenuBar()) {
      if (ImGui::BeginMenu("Archivo")) {
        const bool arena = mapaActual >= 0 && esArena(mapa.tipo);
        if (!copia.abierta) {
          const bool existe = arena && hayCopia(mapa.codigo);
          if (ImGui::MenuItem(existe ? "Abrir la copia multijugador de este mapa" : "Crear copia multijugador de este mapa", nullptr, false, arena)) abrirCopia(mapa.codigo, true);
        } else {
          if (ImGui::MenuItem("Guardar la copia", "Ctrl+S", false, copia.cambios)) guardarCopia();
          if (ImGui::MenuItem("Cerrar la copia (ver el original)")) conPermiso([this] { cerrarCopia(); });
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Abrir la carpeta de las copias")) {
          std::error_code ec; fs::create_directories(dirCopias, ec);
#ifdef _WIN32
          ShellExecuteW(nullptr, L"open", dirCopias.wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#endif
        }
        if (ImGui::MenuItem("Capturar imagen", "F12")) pedirCaptura = true;
        ImGui::Separator();
        if (ImGui::MenuItem("Salir", "Alt+F4")) conPermiso([this] { salir = true; });
        ImGui::EndMenu();
      }
      if (copia.abierta && ImGui::BeginMenu("Editar")) {
        if (ImGui::MenuItem("Deshacer", "Ctrl+Z", false, !pilaDeshacer.empty())) deshacer();
        if (ImGui::MenuItem("Rehacer", "Ctrl+Y", false, !pilaRehacer.empty())) rehacer();
        ImGui::Separator();
        if (ImGui::MenuItem("Poner salida", "5")) ponerHerramienta(Herramienta::Salida);
        if (ImGui::MenuItem("Poner caja de armas", "6", false, copia.binPropio)) ponerHerramienta(Herramienta::Caja);
        if (ImGui::MenuItem("Poner arma suelta", "7", false, copia.binPropio)) ponerHerramienta(Herramienta::Arma);
        if (ImGui::MenuItem("Poner chaleco", "8", false, copia.binPropio)) ponerHerramienta(Herramienta::Chaleco);
        ImGui::Separator();
        if (ImGui::MenuItem("Elegir piezas del mapa", "9", false, copia.binPropio)) ponerHerramienta(Herramienta::Piezas);
        if (ImGui::MenuItem("Poner muro invisible", "0", false, copia.binPropio)) ponerHerramienta(Herramienta::Muro);
        if (ImGui::MenuItem("Poner muro negro", "N", false, copia.binPropio)) ponerHerramienta(Herramienta::MuroNegro);
        if (ImGui::MenuItem("Poner muro con textura", "M", false, copia.binPropio)) ponerHerramienta(Herramienta::MuroTextura);
        if (ImGui::MenuItem("Poner caja (invisible, negra o con textura)", "B", false, copia.binPropio)) ponerHerramienta(Herramienta::CajaMuro);
        ImGui::Separator();
        if (ImGui::MenuItem("Girar 45°", "R", false, selGirable())) girarSeleccion(512);
        if (ImGui::MenuItem("Girar -45°", "Mayús+R", false, selGirable())) girarSeleccion(-512);
        if (ImGui::MenuItem("Borrar", "Supr", false, selEditable() || !carasSel.empty())) borrarSeleccion();
        ImGui::Separator();
        if (ImGui::MenuItem("Limpiar mapa...")) pedirLimpiar();
        ImGui::EndMenu();
      }
      if (ImGui::BeginMenu("Ver")) {
        ImGui::MenuItem("Salas", "1", &capas.salas);
        ImGui::MenuItem("Objetos", "2", &capas.objetos);
        ImGui::MenuItem("Marcadores de objetos", "3", &capas.marcadores);
        ImGui::MenuItem("Nombres de objetos", "4", &capas.etiquetas);
        ImGui::MenuItem("Semitransparentes (cristales)", nullptr, &capas.semitransparentes);
        ImGui::MenuItem("Cajas de las salas", nullptr, &capas.cajasSalas);
        if (copia.abierta) ImGui::MenuItem("Salidas comprobadas (referencia)", nullptr, &capaComprobadas);
        if (copia.abierta) ImGui::MenuItem("Muros y piezas cambiadas", nullptr, &capas.cambios);
        if (copia.abierta && ImGui::MenuItem("Lo que no sale en la partida", nullptr, &capas.delJuego)) soltarOcultos();
        ImGui::MenuItem("Colisiones invisibles del juego", "I", &capas.invisibles);
        ImGui::Separator();
        ImGui::MenuItem("Alambre", "Z", &capas.alambre);
        ImGui::MenuItem("Sin texturas", "X", &capas.sinTextura);
        ImGui::MenuItem("Caras traseras", "C", &capas.carasTraseras);
        ImGui::MenuItem("Niebla", nullptr, &capas.niebla);
        ImGui::Separator();
        ImGui::MenuItem("Aislar la selección", "H", &soloSeleccion);
        if (ImGui::MenuItem("Mostrar todas las salas")) std::fill(salaOculta.begin(), salaOculta.end(), false);
        ImGui::EndMenu();
      }
      if (ImGui::BeginMenu("Cámara")) {
        if (ImGui::MenuItem("Encuadrar la selección", "F")) encuadrar();
        if (ImGui::MenuItem("Vista general del mapa", "Inicio")) cam.vistaGeneral(mapa.mn, mapa.mx, true);
        if (ImGui::MenuItem("Vista desde arriba", "T")) vistaArriba();
        ImGui::Separator();
        float v = float(cam.velocidad);
        if (ImGui::SliderFloat("Velocidad", &v, 200.f, 30000.f, "%.0f", ImGuiSliderFlags_Logarithmic)) cam.velocidad = v;
        float fov = float(cam.fov);
        if (ImGui::SliderFloat("Campo de visión", &fov, 30.f, 100.f, "%.0f°")) cam.fov = fov;
        ImGui::EndMenu();
      }
      if (ImGui::BeginMenu("Mapa")) {
        if (ImGui::MenuItem("Archivos del FOG...", nullptr, false, mapaActual >= 0)) { verArchivos = true; archivosAbierta = ImGui::GetTime(); }
        ImGui::Separator();
        if (ImGui::MenuItem("Mapa anterior", "RePág")) conPermiso([this] { siguienteMapa(-1); });
        if (ImGui::MenuItem("Mapa siguiente", "AvPág")) conPermiso([this] { siguienteMapa(+1); });
        ImGui::EndMenu();
      }
      if (ImGui::BeginMenu("Ayuda")) {
        if (ImGui::MenuItem("Controles", "F1")) { verAyuda = true; ayudaAbierta = ImGui::GetTime(); }
        if (ImGui::MenuItem("Acerca del editor")) { verAcercaDe = true; acercaAbierta = ImGui::GetTime(); }
        ImGui::EndMenu();
      }

      char d[96];
      std::snprintf(d, sizeof d, "%s   %.0f fps", copia.abierta ? (copia.cambios ? "Copia multijugador: SIN GUARDAR" : "Copia multijugador: guardada") : "Visor", fps);
      ImGui::SameLine(ImGui::GetWindowWidth() - ImGui::CalcTextSize(d).x - ImGui::GetFontSize() * 1.6f);
      ImGui::TextColored(estilo::kApagado, "%s", d);
      barra = ImGui::GetWindowHeight();
      ImGui::EndMainMenuBar();
    }

    panelIzq = std::clamp(vp->Size.x * 0.21f, 240.0f, 330.0f * escalaUi);
    panelDer = std::clamp(vp->Size.x * 0.23f, 270.0f, 360.0f * escalaUi);
    const float estadoAlto = ImGui::GetFrameHeight() + 6;
    const float y0 = vp->Pos.y + barra, alto = vp->Size.y - barra - estadoAlto;
    VX = int(panelIzq); VY = int(barra); VW = std::max(1, int(vp->Size.x - panelIzq - panelDer)); VH = std::max(1, int(alto));

    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x, y0), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(panelIzq, alto), ImGuiCond_Always);
    ImGui::Begin("##izq", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x * 0.45f, ImGui::GetStyle().FramePadding.y));
    const bool barraPestanas = ImGui::BeginTabBar("pestanas");
    ImGui::PopStyleVar();
    if (barraPestanas) {
      const int pedida = pestanaPedida;
      pestanaPedida = -1;
      auto fl = [&](int n) { return pedida == n ? ImGuiTabItemFlags_SetSelected : 0; };
      if (copia.abierta && ImGui::BeginTabItem("Copia", nullptr, fl(3))) { pestanaIzq = 3; panelCopia(); ImGui::EndTabItem(); }
      if (ImGui::BeginTabItem("Mapas", nullptr, fl(0))) { pestanaIzq = 0; panelMapas(); ImGui::EndTabItem(); }
      if (ImGui::BeginTabItem("Salas", nullptr, fl(1))) { pestanaIzq = 1; panelSalas(); ImGui::EndTabItem(); }
      if (ImGui::BeginTabItem("Objetos", nullptr, fl(2))) { pestanaIzq = 2; panelObjetos(); ImGui::EndTabItem(); }
      ImGui::EndTabBar();
    }
    ImGui::End();

    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + vp->Size.x - panelDer, y0), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(panelDer, alto), ImGuiCond_Always);
    ImGui::Begin("##der", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoBringToFrontOnFocus);
    panelPropiedades();
    ImGui::End();

    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x, vp->Pos.y + vp->Size.y - estadoAlto), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(vp->Size.x, estadoAlto), ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10, 3));
    ImGui::Begin("##estado", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoSavedSettings);
    barraEstado();
    ImGui::End();
    ImGui::PopStyleVar();

    ImDrawList* fondo = ImGui::GetBackgroundDrawList();
    etiquetas(fondo);
    rotuloMira(fondo);
    ejes(fondo, ImVec2(float(VX) + 46, float(VY + VH) - 46));
    if (mapaActual < 0) {
      const char* t = mapas.empty() ? "No hay mapas en el disco." : "Elige un mapa en la lista de la izquierda.";
      const ImVec2 ts = ImGui::CalcTextSize(t);
      fondo->AddText(ImVec2(VX + (VW - ts.x) * 0.5f, VY + VH * 0.5f), ImGui::GetColorU32(estilo::kApagado), t);
    }

    ventanasEmergentes();
  }

  void siguienteMapa(int paso) {
    if (mapas.empty()) return;
    const int n = int(mapas.size());
    for (int k = 1; k <= n; ++k) {
      const int i = ((mapaActual < 0 ? 0 : mapaActual) + paso * k + n * 4) % n;
      if (abrir(i)) return;
    }
  }

  void vistaArriba() {
    const double ext = std::max({double(mapa.mx[0] - mapa.mn[0]), double(mapa.mx[2] - mapa.mn[2]), 2000.0});
    const double p[3] = {(mapa.mn[0] + mapa.mx[0]) * 0.5, mapa.mn[1] - ext * 0.95, (mapa.mn[2] + mapa.mx[2]) * 0.5};
    cam.viajar(p, 0.0, -1.5607);
  }

  bool comboContenido(const char* id, std::uint32_t& v, bool caja, bool chaleco) {
    bool cambio = false;
    ImGui::SetNextItemWidth(-1);
    const bool abierto = ImGui::BeginCombo(id, nombreContenido(v, caja).c_str());
    if (const char* a = ayudaContenido(v, caja); a && !abierto && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", a);
    if (abierto) {
      for (const std::uint32_t k : contenidosOfrecidos(caja, chaleco)) {
        const bool esp = contenidoEspecial(k), mun = contenidoMunicion(k, caja);
        const bool es = esp ? contenidoEspecial(v) : mun ? contenidoMunicion(v, caja) : v == k;
        if (esp || mun) { const auto c = colorCaja(k); ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(c[0] / 255.f, c[1] / 255.f, c[2] / 255.f, 1)); }
        if (ImGui::Selectable(nombreContenido(k, caja).c_str(), es) && !es) { v = k; cambio = true; }
        if (esp || mun) ImGui::PopStyleColor();
        if (const char* a = ayudaContenido(k, caja); a && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", a);
        if (es) ImGui::SetItemDefaultFocus();
      }
      ImGui::EndCombo();
    }
    return cambio;
  }
  void cambiarContenido(int i, std::uint32_t v) {
    antesDeCambiar();
    mapa.objetos[std::size_t(i)].palabras[9] = v;
    rehacerObjeto(mapa, std::size_t(i));
    gpu.subirMapa(mapa);
  }

  void panelCopia() {
    char t[160];
    std::snprintf(t, sizeof t, "Copia multijugador de %s", copia.codigo.c_str());
    estilo::titulo(t);
    {
      const std::string corta = copia.carpeta.parent_path().filename().string() + "\\" + copia.carpeta.filename().string();
      ImGui::TextColored(estilo::kMuyApagado, "%s", corta.c_str());
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", copia.carpeta.string().c_str());
    }
    ImGui::TextColored(copia.cambios ? ImVec4(1.0f, 0.82f, 0.45f, 1) : estilo::kApagado, "%s", copia.cambios ? "Cambios sin guardar" : "Guardada");
    {
      const float bw = ImGui::CalcTextSize("Guardar").x + ImGui::GetStyle().FramePadding.x * 2;
      ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - bw);
      ImGui::BeginDisabled(!copia.cambios);
      if (ImGui::Button("Guardar")) guardarCopia();
      ImGui::EndDisabled();
      if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Guardar la copia (Ctrl+S)");
    }
    ImGui::Spacing();

    estilo::titulo("Herramienta");
    const ImGuiID zona = ImGui::GetID("cursor_herr");
    struct H { Herramienta h; const char* n; const char* k; std::array<std::uint8_t, 3> c; bool ok; };
    const H hs[] = {{Herramienta::Elegir, "Elegir y mover", "Esc", {150, 178, 255}, true},
                    {Herramienta::Salida, "Poner salida", "5", colorSalidaLinea(), true},
                    {Herramienta::Caja, "Poner caja de armas", "6", colorCategoria(Categoria::CajaArmas), copia.binPropio},
                    {Herramienta::Arma, "Poner arma suelta", "7", colorCategoria(Categoria::ArmaSuelta), copia.binPropio},
                    {Herramienta::Chaleco, "Poner chaleco", "8", colorChaleco(), copia.binPropio},
                    {Herramienta::Piezas, "Elegir piezas del mapa", "9", colorEstado(EstadoCara::Atravesable), copia.binPropio},
                    {Herramienta::Muro, "Poner muro invisible", "0", colorEstado(EstadoCara::Invisible), copia.binPropio},
                    {Herramienta::MuroNegro, "Poner muro negro", "N", kColorNegro, copia.binPropio},
                    {Herramienta::MuroTextura, "Poner muro con textura", "M", kColorTextura, copia.binPropio},
                    {Herramienta::CajaMuro, "Poner caja", "B", colorEstado(EstadoCara::Invisible), copia.binPropio}};
    for (const auto& h : hs) {
      const ImVec4 ic(h.c[0] / 255.f, h.c[1] / 255.f, h.c[2] / 255.f, h.ok ? 1.f : 0.25f);
      ImGui::BeginDisabled(!h.ok);
      if (estilo::opcion(h.n, herr == h.h, zona, &ic, h.k)) ponerHerramienta(h.h);
      ImGui::EndDisabled();
    }
    if (!copia.binPropio)
      { ImGui::PushStyleColor(ImGuiCol_Text, estilo::kMuyApagado); ImGui::TextWrapped("El .BIN de este mapa no tiene la forma que el editor sabe reescribir: solo salidas."); ImGui::PopStyleColor(); }
    if (herr == Herramienta::Caja) { ImGui::TextColored(estilo::kApagado, "Contenido de las cajas nuevas"); comboContenido("##cc", contenidoCaja, true, true); }
    if (herr == Herramienta::Arma) { ImGui::TextColored(estilo::kApagado, "Arma de las nuevas"); comboContenido("##ca", contenidoArma, false, false); }
    if (herr == Herramienta::Piezas) {
      ImGui::TextColored(estilo::kApagado, "Qué se elige con un clic");
      const ImGuiID za = ImGui::GetID("cursor_alcance");
      struct A { Alcance a; const char* n; const char* d; };
      for (const auto& a : {A{Alcance::Pieza, "Pieza suelta", "Todo lo que va unido: un adorno, un muro bajo...\nLas paredes y el suelo de una sala suelen ser una sola pieza."},
                            A{Alcance::Superficie, "Superficie", "Las caras unidas en el mismo plano: una pared, un suelo."},
                            A{Alcance::Cara, "Una cara", "Solo el trozo que se pincha."}, A{Alcance::Sala, "La sala entera", "Todas las caras de la sala."}}) {
        if (estilo::opcion(a.n, alcance == a.a, za)) alcance = a.a;
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", a.d);
      }
      nota(estilo::kMuyApagado, "Clic: elegir. Mayús+clic: sumar o quitar de lo elegido. Supr: quitar del mapa.");
    } else if (esMuro(herr)) {
      ImGui::TextColored(estilo::kApagado, "Alto");
      ImGui::SetNextItemWidth(-1);
      ImGui::SliderInt("##alto", &altoMuro, 60, 1200, "%d");
      if (herr == Herramienta::CajaMuro) {
        ImGui::TextColored(estilo::kApagado, "Giro (R: 45°)");
        ImGui::SetNextItemWidth(-1);
        deslizadorGiro("##giro_caja", giroCaja);
        const char* const aspectos[3] = {"No se ve", "Negra", "Textura"};
        cajaTipo = estilo::conmutador(aspectos, 3, cajaTipo, ImGui::GetID("cursor_caja_tipo"));
      }
      if (tipoNuevo() == 2) {
        if (hayFantasma && salaFantasma >= 0) salaGaleria = salaFantasma;
        if (salaGaleria < 0) {
          double c[3]; int s = -1;
          salaGaleria = sueloBajoRaton(VX + VW / 2.0, VY + VH / 2.0, c, s) ? s : 0;
        }
        if (const Imagen* x = galeria(salaGaleria, pielNueva)) usarImagen(*x);
      }
      if (tipoNuevo() == 1) {
        ImGui::TextColored(estilo::kApagado, "Fundido alrededor");
        ImGui::SetNextItemWidth(-1);
        ImGui::SliderInt("##fundido", &fundidoMuro, 0, kFundidoMax, "%d");
      }
      nota(estilo::kMuyApagado, tipoNuevo() == 2 && pielNueva.w == 0 ? "Elige una textura de la lista, o coge una del mapa."
                                : hayPrimero ? (esPared(herr) ? "Clic: segundo punto. Mayús+clic: y seguir con otro muro. Esc: dejarlo." : "Clic: la esquina contraria. Esc: dejarlo.")
                                             : esPared(herr) ? "Clic en el suelo: primer punto del muro." : "Clic en el suelo: primera esquina.");
      if (hayFantasma && salaFantasma >= 0) ImGui::TextColored(estilo::kMuyApagado, "Sala %d: quedan %td bytes", salaFantasma, std::max<std::ptrdiff_t>(0, planificarZonas(mapa).hueco(salaFantasma)));
      else ImGui::TextColored(estilo::kMuyApagado, " ");
    } else if (herr != Herramienta::Elegir) {
      ImGui::TextColored(estilo::kApagado, "Hacia dónde mira");
      const ImGuiID zg = ImGui::GetID("cursor_giro");
      if (estilo::opcion("A lo más despejado", !giroFijo, zg)) giroFijo = false;
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", "Busca la dirección con más sitio libre.\nUna caja junto a una pared le da la espalda.");
      if (estilo::opcion("Giro fijo", giroFijo, zg, nullptr, "R") && !giroFijo) { giroFijo = true; giroNuevo = 0; }
      if (giroFijo) { ImGui::SetNextItemWidth(-1); deslizadorGiro("##giro_nuevo", giroNuevo); }
      nota(estilo::kMuyApagado, "Pulsa en el suelo y, sin soltar, arrastra hacia donde quieras que mire. Un clic sin arrastrar usa el giro de arriba. "
                                "Ctrl: de 45° en 45°. Mayús: poner varias. Esc: terminar.");
      if (herr == Herramienta::Caja) nota(estilo::kMuyApagado, "Una caja se abre por cualquier lado al que se llegue: verde, cabe un jugador; rojo, no.");
    }
    ImGui::Spacing();

    estilo::titulo("Acciones");
    const float bw = ImGui::GetContentRegionAvail().x;
    if (ImGui::Button("Limpiar mapa...", ImVec2(bw, 0))) pedirLimpiar();
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Quita de una vez las salidas, las cajas y las armas\ny chalecos sueltos, para empezar de cero.");
    if (ImGui::Button("Repartir 12 salidas", ImVec2(bw, 0))) salidasDeReferencia(12);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Como hace hoy el modo multijugador: de las salidas probadas con el juego,\nla más cerca del inicio y luego cada una la más lejos de las demás.");
    if (copia.binPropio) {
      if (ImGui::Button("Objetos del juego", ImVec2(bw, 0))) recuperarOriginales();
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("Pone otra vez todos los objetos del disco: sus cajas y armas,\ny los cristales, puertas y adornos que hayas quitado o movido.\nLas salidas no cambian.");
      ImGui::BeginDisabled(mapa.geo.caras.empty());
      if (ImGui::Button("Piezas del juego", ImVec2(bw, 0))) { antesDeCambiar(); mapa.geo.caras.clear(); rehacerSalas(mapa); gpu.subirMapa(mapa); caraEncima = -1; }
      ImGui::EndDisabled();
      if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Deja todas las caras de las salas como en el disco.\nLos muros invisibles no cambian.");
      std::string e;
      const auto b = escribirBin(mapa, e);
      if (!b.empty()) {
        ImGui::TextColored(estilo::kMuyApagado, ".BIN: %s bytes (disco: %s)", fmtMiles(long(b.size())).c_str(), fmtMiles(long(mapa.bin.size())).c_str());
        const auto d = escribirDlf(mapa.dlf, b, e);
        if (!d.empty()) ImGui::TextColored(estilo::kMuyApagado, "DLF.RFF: %s bytes (disco: %s)", fmtMiles(long(d.size())).c_str(), fmtMiles(long(mapa.dlf.size())).c_str());
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("El juego lee el .BIN que va dentro de DLF.RFF:\nla copia guarda los dos.");
        const auto pz = planificarZonas(mapa);
        ImGui::TextColored(estilo::kMuyApagado, "Zonas de contacto: %u de %u", pz.usadas, pz.tope);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Lo que hace que una caja se abra o un arma se recoja.\nCada caja y cada arma usa una, y además ocupa sitio en su sala.");
      } else {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.6f, 0.4f, 1)); ImGui::TextWrapped("No se puede guardar: %s.", e.c_str()); ImGui::PopStyleColor();
      }
    }
    ImGui::Spacing();

    ImGui::BeginChild("##lista_copia");
    const ImGuiID zl = ImGui::GetID("cursor_copia");
    std::snprintf(t, sizeof t, "Salidas (%zu)", copia.salidas.size());
    estilo::titulo(t);
    const auto cs = colorSalidaLinea();
    const ImVec4 ics(cs[0] / 255.f, cs[1] / 255.f, cs[2] / 255.f, 1);
    if (const auto g = avisoPocasSalidas(); !g.empty()) nota(ImVec4(1.0f, 0.82f, 0.45f, 1), g.c_str());
    for (std::size_t i = 0; i < copia.salidas.size(); ++i) {
      const auto& s = copia.salidas[i];
      char et[64], der[48];
      std::snprintf(et, sizeof et, "Salida %zu", i + 1);
      std::snprintf(der, sizeof der, "%d, %d, %d", s.p[0], s.p[1], s.p[2]);
      bool doble = false;
      ImGui::PushID(int(i));
      if (estilo::opcion(et, sel.tipo == Seleccion::SalidaLinea && sel.indice == int(i), zl, &ics, der, &doble)) sel = {Seleccion::SalidaLinea, int(i)};
      if (doble) { sel = {Seleccion::SalidaLinea, int(i)}; encuadrar(); }
      ImGui::PopID();
    }
    for (Categoria c : {Categoria::CajaArmas, Categoria::ArmaSuelta}) {
      std::snprintf(t, sizeof t, "%s (%d)", c == Categoria::CajaArmas ? "Cajas de armas" : "Armas y chalecos sueltos", mapa.contar(c));
      ImGui::Spacing();
      estilo::titulo(t);
      if (c == Categoria::CajaArmas && cajasQueDaranMunicion())
        nota(ImVec4(1.0f, 0.82f, 0.45f, 1), "Sin ninguna caja ESPECIAL ni MUNICIÓN en el mapa, las cajas de arma dan munición en vez del arma.");
      for (const auto& o : mapa.objetos) {
        if (o.cat != c) continue;
        const auto col = colorObjeto(o);
        const ImVec4 ic(col[0] / 255.f, col[1] / 255.f, col[2] / 255.f, 1);
        char et[64];
        std::snprintf(et, sizeof et, "%03d  %s", o.indice, nombreContenido(o.palabras[9], c == Categoria::CajaArmas).c_str());
        bool doble = false;
        if (estilo::opcion(et, sel.tipo == Seleccion::Objeto && sel.indice == o.indice, zl, &ic, nullptr, &doble)) sel = {Seleccion::Objeto, o.indice};
        if (doble) { sel = {Seleccion::Objeto, o.indice}; encuadrar(); }
      }
    }
    {
      std::vector<const Objeto*> cambiados;
      std::size_t k = 0;
      for (const auto& o : mapa.objetos)
        if (!esCajaOArma(o)) { if (k < disco_.size() && decoradoCambiado(o, disco_[k])) cambiados.push_back(&o); ++k; }
      if (!cambiados.empty()) {
        std::snprintf(t, sizeof t, "Objetos del mapa cambiados (%zu)", cambiados.size());
        ImGui::Spacing();
        estilo::titulo(t);
      }
      for (const auto* o : cambiados) {
        const auto col = o->quitado ? colorEstado(EstadoCara::Quitada) : colorObjeto(*o);
        const ImVec4 ic(col[0] / 255.f, col[1] / 255.f, col[2] / 255.f, 1);
        char et[64];
        std::snprintf(et, sizeof et, "%03d  %s", o->indice, o->modelo.c_str());
        bool doble = false;
        if (estilo::opcion(et, sel.tipo == Seleccion::Objeto && sel.indice == o->indice, zl, &ic, o->quitado ? "quitado" : "movido", &doble)) { ponerHerramienta(Herramienta::Elegir); sel = {Seleccion::Objeto, o->indice}; }
        if (doble) encuadrar();
      }
    }
    if (!mapa.geo.muros.empty()) {
      std::snprintf(t, sizeof t, "Muros puestos (%zu)", mapa.geo.muros.size());
      ImGui::Spacing();
      estilo::titulo(t);
      const auto col = colorEstado(EstadoCara::Invisible);
      const ImVec4 icInvisible(col[0] / 255.f, col[1] / 255.f, col[2] / 255.f, 1), icNegro(kColorNegro[0] / 255.f, kColorNegro[1] / 255.f, kColorNegro[2] / 255.f, 1),
          icTextura(kColorTextura[0] / 255.f, kColorTextura[1] / 255.f, kColorTextura[2] / 255.f, 1);
      for (std::size_t i = 0; i < mapa.geo.muros.size(); ++i) {
        const auto& w = mapa.geo.muros[i];
        const ImVec4& ic = w.textura ? icTextura : w.negro ? icNegro : icInvisible;
        char et[64], der[48];
        std::snprintf(et, sizeof et, "%s %s %zu", w.caja ? "Caja" : "Muro", aspectoMuro(w), i + 1);
        std::snprintf(der, sizeof der, "sala %d", w.sala);
        bool doble = false;
        ImGui::PushID(int(i) + 10000);
        if (estilo::opcion(et, sel.tipo == Seleccion::Muro && sel.indice == int(i), zl, &ic, der, &doble)) { ponerHerramienta(Herramienta::Elegir); sel = {Seleccion::Muro, int(i)}; }
        if (doble) encuadrar();
        ImGui::PopID();
      }
    }
    if (!mapa.geo.caras.empty()) {
      ImGui::Spacing();
      estilo::titulo("Piezas cambiadas");
      for (int e = 1; e < int(EstadoCara::Cuantos); ++e) {
        const auto n = std::count_if(mapa.geo.caras.begin(), mapa.geo.caras.end(), [&](const auto& q) { return int(q.second) == e; });
        if (!n) continue;
        const auto col = colorEstado(EstadoCara(e));
        ImGui::TextColored(ImVec4(col[0] / 255.f, col[1] / 255.f, col[2] / 255.f, 1), "%s", nombreEstado(EstadoCara(e)));
        ImGui::SameLine(130);
        ImGui::Text("%d caras", int(n));
      }
    }
    ImGui::EndChild();
  }

  static void nota(const ImVec4& c, const char* t) { ImGui::PushStyleColor(ImGuiCol_Text, c); ImGui::TextWrapped("%s", t); ImGui::PopStyleColor(); }

  void botonesEstado(const std::vector<std::int32_t>& caras) {
    const float bw = ImGui::GetContentRegionAvail().x;
    struct B { EstadoCara e; const char* n; const char* d; };
    for (const auto& b : {B{EstadoCara::Quitada, "Quitar del mapa", "Ni se ve ni choca, y deja sitio en su sala para poner\notras cosas. Si se quita un suelo queda un hueco y se cae por él."},
                          B{EstadoCara::Atravesable, "Hacer atravesable", "Se ve, pero el jugador la cruza.\nLas balas siguen dando en ella."},
                          B{EstadoCara::Invisible, "Hacer invisible", "No se ve, pero el jugador choca.\nLas balas la cruzan."},
                          B{EstadoCara::Solida, "Hacer sólida", "Para lo que se ve y en el juego se cruza:\nel jugador choca con ello."},
                          B{EstadoCara::Normal, "Como en el juego", "Deshace los cambios de estas caras."}}) {
      if (ImGui::Button(b.n, ImVec2(bw, 0))) estadoCaras(caras, b.e);
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", b.d);
    }
  }
  void propiedadesPiezas() {
    char t[96];
    std::snprintf(t, sizeof t, "Elegido: %zu caras", carasSel.size());
    estilo::titulo(t);
    int ven = 0, chocan = 0;
    std::set<int> salas;
    std::map<EstadoCara, int> por;
    for (const auto i : carasSel) {
      const auto& c = mapa.caras[std::size_t(i)];
      const auto e = mapa.estado(c);
      ven += c.material && e != EstadoCara::Invisible && e != EstadoCara::Quitada;
      chocan += (c.choca && e != EstadoCara::Atravesable && e != EstadoCara::Quitada) || e == EstadoCara::Solida;
      salas.insert(c.sala);
      if (e != EstadoCara::Normal) ++por[e];
    }
    if (salas.size() == 1) {
      estilo::dato("Sala", "%d", *salas.begin());
      if (copia.abierta) estilo::dato("Quedan en la sala", "%td bytes", planificarZonas(mapa).hueco(*salas.begin()));
    } else estilo::dato("Salas", "%zu", salas.size());
    estilo::dato("Se ven", "%d", ven);
    estilo::dato("Chocan", "%d", chocan);
    for (const auto& [e, n] : por) estilo::dato(nombreEstado(e), "%d", n);
    float c[6];
    if (cajaSeleccion(c)) estilo::dato("Tamaño", "%.0f x %.0f x %.0f", c[3] - c[0], c[4] - c[1], c[5] - c[2]);
    if (alcance == Alcance::Pieza && salas.size() == 1 && carasSel.size() * 2 > std::size_t(mapa.salas[std::size_t(*salas.begin())].poligonos))
      nota(estilo::kApagado, "Es casi toda la sala: su suelo y sus paredes son una sola pieza. Para una pared, elige Superficie o Una cara.");
    ImGui::Spacing();
    botonesEstado({carasSel.begin(), carasSel.end()});
    ImGui::Spacing();
    if (ImGui::Button("Encuadrar (F)")) encuadrar();
  }
  void propiedadesMuro(int i) {
    char t[96];
    Muro w = mapa.geo.muros[std::size_t(i)];
    std::snprintf(t, sizeof t, "%s %s %d", w.caja ? "Caja" : "Muro", aspectoMuro(w), i + 1);
    estilo::titulo(t);
    ImGui::PushStyleColor(ImGuiCol_Text, estilo::kApagado);
    ImGui::TextWrapped("%s", w.seVe() && !w.choca ? "Tapa lo que hay detrás, pero el jugador lo cruza andando. Ocupa mucho menos: para donde queda poco sitio."
                             : w.textura ? "Se ve con la textura elegida, por los dos lados, y frena al jugador y a las balas."
                             : w.negro ? "Frena al jugador y a las balas, y tapa lo que hay detrás. El mapa se va oscureciendo al acercarse a él."
                                     : "Frena al jugador por todos los lados. No se ve y las balas lo cruzan.");
    ImGui::PopStyleColor();
    ImGui::Spacing();
    bool cambio = false;
    const char* const colores[3] = {"No se ve", w.caja ? "Negra" : "Negro", "Textura"};
    auto cambiarTipo = [&](const Muro& q) { cambiarMuro(i, q); w = mapa.geo.muros[std::size_t(i)]; };
    const int tipo = w.textura ? 2 : w.negro ? 1 : 0;
    if (const int n = estilo::conmutador(colores, 3, tipo, ImGui::GetID("cursor_negro")); n != tipo) {
      Muro q = w;
      q.negro = n == 1; q.textura = n == 2;
      if (q.textura && (q.piel.w == 0 || !materialPiel(mapa, q))) {
        const int luz = q.piel.luz;
        q.piel = pielNueva;
        if (q.piel.w == 0 || !materialPiel(mapa, q))
          for (const auto& x : imagenes(mapa)) if (paginaEnSala(mapa, std::size_t(w.sala), x.pag)) { q.piel = pielDe(x); break; }
        q.piel.luz = luz;
        ajustarVeces(q);
      }
      cambiarTipo(q);
    }
    if (w.seVe()) {
      const char* const pasos[2] = {"Frena al jugador", "Se cruza"};
      if (const bool n = estilo::conmutador(pasos, 2, !w.choca, ImGui::GetID("cursor_choca")) == 0; n != w.choca) { Muro q = w; q.choca = n; cambiarTipo(q); }
    }
    if (w.textura) {
      if (const Imagen* x = galeria(w.sala, w.piel)) { usarImagen(*x); w = mapa.geo.muros[std::size_t(i)]; }
      const float medio = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2;
      if (ImGui::Button("Girar la imagen", ImVec2(medio, 0))) { Muro q = w; q.piel.orient = orientar(q.piel.orient, true); ajustarVeces(q); cambiarTipo(q); }
      ImGui::SameLine();
      if (ImGui::Button("En espejo", ImVec2(medio, 0))) { Muro q = w; q.piel.orient = orientar(q.piel.orient, false); cambiarTipo(q); }
      auto deslizador = [&](const char* nombre, const char* id, std::int32_t& v, int a, int b, const char* fmt, const char* ayuda) {
        ImGui::TextColored(estilo::kApagado, "%s", nombre);
        ImGui::SetNextItemWidth(-1);
        cambio |= ImGui::SliderInt(id, &v, a, b, fmt, ImGuiSliderFlags_AlwaysClamp);
        if (ImGui::IsItemActivated()) antesDeCambiar();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", ayuda);
      };
      deslizador("Veces a lo ancho", "##veces_x", w.piel.nx, 1, kMaxVeces, "%d", "Cuántas veces se repite la imagen. Con 1 se estira hasta llenar el muro.");
      deslizador("Veces a lo alto", "##veces_y", w.piel.ny, 1, kMaxVeces, "%d", "Cuántas veces se repite la imagen. Con 1 se estira hasta llenar el muro.");
      deslizador("Luz", "##luz_muro", w.piel.luz, 0, 200, "%d %%", "100 % = la misma luz que las paredes de alrededor.");
    }
    if (w.negro) {
      estilo::titulo("Fundido alrededor");
      ImGui::SetNextItemWidth(-1);
      cambio |= ImGui::SliderInt("##fundido_muro", &w.fundido, 0, kFundidoMax, "%d");
      if (ImGui::IsItemActivated()) antesDeCambiar();
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", "Hasta qué distancia del muro se oscurece el mapa (0 = nada).\nLos fondos negros del propio juego usan unos 300.");
    }
    const char* titulos[2] = {w.caja ? (w.giro ? "Una esquina (sin girar)" : "Una esquina (en el suelo)") : "Un extremo (en el suelo)", w.caja ? "La esquina contraria" : "El otro extremo"};
    for (int k = 0; k < 2; ++k) {
      estilo::titulo(titulos[k]);
      ImGui::PushID(k);
      ImGui::SetNextItemWidth(-1);
      cambio |= ImGui::InputScalarN("##p", ImGuiDataType_S32, k ? w.b : w.a, 3, nullptr, nullptr, "%d");
      if (ImGui::IsItemActivated()) antesDeCambiar();
      ImGui::PopID();
    }
    estilo::titulo("Alto");
    ImGui::SetNextItemWidth(-1);
    cambio |= ImGui::SliderInt("##alto_muro", &w.alto, 60, 1200, "%d");
    if (ImGui::IsItemActivated()) antesDeCambiar();
    if (w.caja) {
      estilo::titulo("Giro");
      ImGui::SetNextItemWidth(-1);
      cambio |= deslizadorGiro("##giro_muro", w.giro);
      if (ImGui::IsItemActivated()) antesDeCambiar();
    }
    if (cambio) colocarMuro(i, w);
    const Muro q = mapa.geo.muros[std::size_t(i)];
    ImGui::Spacing();
    estilo::dato("Sala", "%d", q.sala);
    estilo::dato("Ocupa", "%zu bytes", bytesMuro(mapa.geo.muros, std::size_t(i)));
    estilo::dato("Quedan en la sala", "%td bytes", std::max<std::ptrdiff_t>(0, planificarZonas(mapa).hueco(q.sala)));
    ImGui::Spacing();
    if (ImGui::Button("Encuadrar (F)")) encuadrar();
    ImGui::SameLine();
    if (ImGui::Button("Borrar (Supr)")) borrarSeleccion();
  }

  static void alLadoSiCabe(const char* boton) {
    const auto& e = ImGui::GetStyle();
    const float fin = ImGui::GetItemRectMax().x + e.ItemSpacing.x + ImGui::CalcTextSize(boton).x + e.FramePadding.x * 2;
    if (fin <= ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x) ImGui::SameLine();
  }
  static bool deslizadorGiro(const char* id, int& giro) {
    char fmt[48];
    std::snprintf(fmt, sizeof fmt, "giro %%d  (%.0f°)", giro * 360.0 / 4096.0);
    return ImGui::SliderInt(id, &giro, 0, 4095, fmt, ImGuiSliderFlags_AlwaysClamp);
  }

  bool camposPosicion(std::int32_t p[3], int& rumbo, bool rumboAuto) {
    bool cambio = false;
    estilo::titulo("Posición (juego, y arriba)");
    ImGui::SetNextItemWidth(-1);
    std::int32_t q[3] = {p[0], p[1], p[2]};
    if (ImGui::InputScalarN("##pos", ImGuiDataType_S32, q, 3, nullptr, nullptr, "%d")) { std::memcpy(p, q, 12); cambio = true; }
    if (ImGui::IsItemActivated()) antesDeCambiar();
    if (rumboAuto) {
      bool aut = rumbo < 0;
      if (ImGui::Checkbox("Automático (lo elige el juego)", &aut)) { antesDeCambiar(); rumbo = aut ? -1 : 0; cambio = true; }
    }
    if (rumbo >= 0) {
      ImGui::SetNextItemWidth(-1);
      int r = rumbo;
      const bool movido = deslizadorGiro("##rumbo", r);
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", "Hacia dónde mira. También: arrastra la punta de su flecha en el mapa (Ctrl: de 45° en 45°), o R.");
      if (ImGui::IsItemActivated()) { antesDeCambiar(); tomarGiro(); }
      if (movido) { rumbo = r; cambio = true; }
    }
    return cambio;
  }

  void propiedadesSalida(int i) {
    char t[96];
    std::snprintf(t, sizeof t, "Salida %d", i + 1);
    estilo::titulo(t);
    const auto c = colorSalidaLinea();
    ImGui::TextColored(ImVec4(c[0] / 255.f, c[1] / 255.f, c[2] / 255.f, 1), "Salida de jugador del modo multijugador");
    ImGui::TextColored(estilo::kMuyApagado, "Se guarda en salidas.txt");
    ImGui::Spacing();
    auto& s = copia.salidas[std::size_t(i)];
    std::int32_t p[3] = {s.p[0], s.p[1], s.p[2]};
    int r = s.rumbo;
    if (camposPosicion(p, r, true)) {
      std::memcpy(s.p, p, 12);
      if (s.rumbo < 0 && r >= 0) r = miraSel();
      s.rumbo = r;
    }
    if (s.rumbo >= 0) {
      const std::int32_t q[3] = {s.p[0], s.p[1] - kAlturaPie, s.p[2]};
      if (const double d = paredDelante(mapa, q, s.rumbo); d < kParedCerca) ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.4f, 1), "¡Mira a una pared! (a %.0f)", d);
    }
    if (ImGui::Button("Mirar a lo más despejado", ImVec2(ImGui::GetContentRegionAvail().x, 0))) girarADespejado();
    double ys = 0; int sala = -1;
    if (sueloBajo(mapa, s.p[0], s.p[1], s.p[2], ys, sala, 40)) estilo::dato("Sobre el suelo", "%ld  (de pie = %d)", std::lround(s.p[1] - ys), kAlturaPie);
    else ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.4f, 1), "¡Sin suelo debajo!");
    ImGui::Spacing();
    if (ImGui::Button("Al suelo")) {
      if (sueloBajo(mapa, s.p[0], s.p[1], s.p[2], ys, sala, 200)) { antesDeCambiar(); s.p[1] = std::int32_t(std::lround(ys)) + kAlturaPie; }
    }
    alLadoSiCabe("Encuadrar (F)");
    if (ImGui::Button("Encuadrar (F)")) encuadrar();
    alLadoSiCabe("Borrar (Supr)");
    if (ImGui::Button("Borrar (Supr)")) borrarSeleccion();
  }

  bool edicionObjeto(int i) {
    auto& o = mapa.objetos[std::size_t(i)];
    ImGui::Spacing();
    estilo::titulo(o.cat == Categoria::CajaArmas ? "Contenido de la caja" : "Arma o chaleco");
    std::uint32_t v = o.palabras[9];
    if (comboContenido("##cont", v, o.cat == Categoria::CajaArmas, true)) cambiarContenido(i, v);
    if (contenidoRetirado(o.palabras[9], o.cat == Categoria::CajaArmas)) nota(ImVec4(1.0f, 0.6f, 0.4f, 1), "Esta arma ya no se usa en multijugador.");
    if (o.claseId == 0x48 && cajaDeArmaNormal(o.palabras[9]) && !hayCajasDelPort())
      nota(ImVec4(1.0f, 0.82f, 0.45f, 1), "En el juego dará munición y no el arma: en este mapa no hay ninguna caja ESPECIAL ni MUNICIÓN.");
    int r = miraDe(o);
    std::int32_t p[3] = {o.pos[0], o.pos[1], o.pos[2]};
    if (camposPosicion(p, r, false)) {
      if (std::memcmp(p, o.pos, 12) != 0) posicionSeleccion(p);
      if (r != miraDe(mapa.objetos[std::size_t(i)])) ponerMira(r);
    }
    if (esCaja(mapa.objetos[std::size_t(i)])) {
      const auto& c = mapa.objetos[std::size_t(i)];
      const auto l = ladosLibres(mapa, c.pos, miraDe(c), i);
      const int n = int(std::count(l.begin(), l.end(), true));
      if (!n) ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.4f, 1), "¡No se puede llegar a ella!");
      else estilo::dato("Se llega por", n == 1 ? "%d lado de 4%s" : "%d lados de 4%s", n, l[0] ? "" : " (el frente, no)");
    }
    if (ImGui::Button("Mirar a lo más despejado", ImVec2(ImGui::GetContentRegionAvail().x, 0))) girarADespejado();
    auto& ob = mapa.objetos[std::size_t(i)];
    double ys = 0; int sala = -1;
    if (sueloBajo(mapa, ob.pos[0], ob.pos[1], ob.pos[2], ys, sala, 40)) estilo::dato("Sobre el suelo", "%ld  (sala %d)", std::lround(ob.pos[1] - ys), sala);
    else ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.4f, 1), "¡Sin suelo debajo!");
    if (!ob.salas.empty()) {
      const int mas = planificarZonas(mapa).libres(int(ob.salas[0]));
      estilo::dato("Sitio en su sala", mas == 1 ? "cabe %d más" : "caben %d más", mas);
    }
    if (ImGui::Button("Al suelo")) {
      if (sueloBajo(mapa, ob.pos[0], ob.pos[1], ob.pos[2], ys, sala, 200)) {
        antesDeCambiar();
        std::int32_t q[3] = {ob.pos[0], std::int32_t(std::lround(ys)) + alturaSobreSuelo(ob), ob.pos[2]};
        posicionSeleccion(q);
      }
    }
    alLadoSiCabe("Borrar (Supr)");
    if (ImGui::Button("Borrar (Supr)")) { borrarSeleccion(); return false; }
    ImGui::Spacing();
    return true;
  }

  void edicionDecorado(int i) {
    const float bw = ImGui::GetContentRegionAvail().x;
    ImGui::Spacing();
    if (mapa.objetos[std::size_t(i)].quitado) {
      nota(estilo::kApagado, "Quitado del mapa: en la partida no se ve ni choca.");
      if (ImGui::Button("Volver a ponerlo", ImVec2(bw, 0))) quitarDecorado(i, false);
    } else {
      const auto& o = mapa.objetos[std::size_t(i)];
      std::int32_t p[3] = {o.pos[0], o.pos[1], o.pos[2]};
      const int r0 = anguloJuego(o.rumbo);
      int r = r0;
      if (camposPosicion(p, r, false)) {
        if (std::memcmp(p, o.pos, 12) != 0) posicionSeleccion(p);
        if (r != r0) ponerMira(r);
      }
      if (ImGui::Button("Quitar del mapa (Supr)", ImVec2(bw, 0))) quitarDecorado(i, true);
    }
    const Objeto* d = delDisco(i);
    ImGui::BeginDisabled(!d || !decoradoCambiado(mapa.objetos[std::size_t(i)], *d));
    if (ImGui::Button("Como en el juego", ImVec2(bw, 0))) decoradoDelDisco(i);
    ImGui::EndDisabled();
    if (esLuz(mapa.objetos[std::size_t(i)])) nota(estilo::kMuyApagado, "Es una luz: se quita o se mueve la lámpara, no la claridad que da en las paredes.");
    ImGui::Spacing();
  }

  void panelMapas() {

    const std::string actual = mapaActual >= 0 ? mapas[std::size_t(mapaActual)].codigo : "";
    if (actual != vistaNueva) {
      vistaVieja = vistaNueva; vistaNueva = actual; vistaT = ImGui::GetTime();
      listaMapas = mapaActual >= 0 && !esArena(mapas[std::size_t(mapaActual)].tipo);
    }
    const char* const listas[] = {"Multijugador", "Un jugador"};
    listaMapas = estilo::conmutador(listas, 2, listaMapas, ImGui::GetID("cursor_listas"));
    ImGui::Spacing();
    Vista* vn = vista(vistaNueva);
    Vista* vv = vista(vistaVieja);
    if (listaMapas == 0 && (vn || vv)) {
      const float w = ImGui::GetContentRegionAvail().x;
      const float h = w * 0.5f;
      const ImVec2 p = ImGui::GetCursorScreenPos();
      ImDrawList* dl = ImGui::GetWindowDrawList();
      const float k = std::clamp(float(ImGui::GetTime() - vistaT) / 0.3f, 0.0f, 1.0f);
      auto pinta = [&](Vista* v, float a) {
        if (!v || a <= 0) return;

        const float ar = float(v->w) / std::max(1, v->h);
        float u0 = 0, u1 = 1, v0 = 0, v1 = 1;
        if (ar > 2.0f) { const float m = (1 - 2.0f / ar) * 0.5f; u0 = m; u1 = 1 - m; }
        else { const float m = (1 - ar / 2.0f) * 0.5f; v0 = m; v1 = 1 - m; }
        dl->AddImage((ImTextureID)(intptr_t)v->tex, p, ImVec2(p.x + w, p.y + h), ImVec2(u0, v0), ImVec2(u1, v1), IM_COL32(255, 255, 255, int(255 * a)));
      };
      if (vv && k < 1) pinta(vv, 1.0f);
      pinta(vn, vv ? k : 1.0f);
      ImGui::Dummy(ImVec2(w, h));
    }
    if (listaMapas == 0) estadoEnLinea();
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##filtro", "Buscar mapa (código o nombre)", filtroBuf, sizeof filtroBuf);
    std::string f = filtroBuf;
    std::transform(f.begin(), f.end(), f.begin(), ::toupper);
    ImGui::BeginChild("##lista_mapas", ImVec2(0, 0), ImGuiChildFlags_None);
    const ImGuiID zona = ImGui::GetID("cursor_mapas");
    struct G { TipoMapa t; const char* n; };
    const G grupos[] = {{TipoMapa::Minijuego, "Arenas del minijuego"}, {TipoMapa::DosJugadores, "Mapas de dos jugadores"}, {TipoMapa::UnJugador, "Misiones de un jugador"}, {TipoMapa::Otro, "Otros"}};
    const auto cs = colorSalidaLinea();
    const ImVec4 ic(cs[0] / 255.f, cs[1] / 255.f, cs[2] / 255.f, 1);
    bool alguno = false;
    for (const auto& g : grupos) {
      if (f.empty() && esArena(g.t) != (listaMapas == 0)) continue;
      bool hay = false;
      for (int i = 0; i < int(mapas.size()); ++i) {
        const auto& m = mapas[std::size_t(i)];
        if (m.tipo != g.t) continue;
        if (!f.empty()) {
          std::string a = m.codigo + " " + m.nombre;
          std::transform(a.begin(), a.end(), a.begin(), ::toupper);
          if (a.find(f) == std::string::npos) continue;
        }
        if (!hay) { ImGui::Spacing(); estilo::titulo(g.n); hay = alguno = true; }

        const bool con = hayCopia(m.codigo);
        const std::string et = (m.nombre.empty() ? m.codigo : m.nombre) + "##" + m.codigo;
        const std::string der = con ? "copia" : m.codigo;
        if (!estilo::opcion(et.c_str(), i == mapaActual, zona, con ? &ic : nullptr, der.c_str())) continue;
        if (con && !(copia.abierta && copia.codigo == m.codigo)) conPermiso([this, c = m.codigo] { abrirCopia(c, false); });
        else if (!con && i != mapaActual) conPermiso([this, i] { abrir(i); });
      }
    }
    if (!alguno) nota(estilo::kApagado, "Ningún mapa coincide.");
    ImGui::EndChild();
  }

  void estadoEnLinea() {
    const bool arena = mapaActual >= 0 && esArena(mapa.tipo), con = arena && hayCopia(mapa.codigo);
    nota(estilo::kApagado, !arena ? "Elige un mapa de la lista." : copia.abierta ? "Es la copia multijugador: se puede editar."
                           : con ? "Es el original. Este mapa tiene copia." : "Es el original: aún no tiene copia.");
    ImGui::BeginDisabled(!arena);
    if (ImGui::Button(copia.abierta ? "Ver el original" : con ? "Abrir la copia" : "Crear copia y editar", ImVec2(-1, 0))) {
      if (copia.abierta) conPermiso([this] { cerrarCopia(); });
      else abrirCopia(mapa.codigo, true);
    }
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered())
      ImGui::SetTooltip(copia.abierta || con ? "El original del juego no se toca nunca." : "Hace una copia de este mapa solo para el modo multijugador, con sus propias\nsalidas, cajas y armas. El original del juego no se toca.");
    ImGui::Spacing();
  }

  void panelSalas() {
    if (mapaActual < 0) { ImGui::TextColored(estilo::kApagado, "Sin mapa."); return; }
    ImGui::TextColored(estilo::kApagado, "%zu salas. Clic: elegir; doble clic: encuadrar.", mapa.salas.size());
    ImGui::BeginChild("##lista_salas");
    const ImGuiID zona = ImGui::GetID("cursor_salas");
    for (std::size_t i = 0; i < mapa.salas.size(); ++i) {
      const auto& s = mapa.salas[i];
      char et[80], der[48];
      std::snprintf(et, sizeof et, "%02zu  %s", i, s.nombre.c_str());
      std::snprintf(der, sizeof der, "%s tri%s", fmtMiles(s.triangulos).c_str(), salaOculta[i] ? "  (oculta)" : "");
      ImGui::PushID(int(i));

      bool ver = !salaOculta[i];
      ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(2, 2));
      if (ImGui::Checkbox("##ver", &ver)) salaOculta[i] = !ver;
      ImGui::PopStyleVar();
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("Ver u ocultar la sala (solo en el editor)");
      ImGui::SameLine();
      bool doble = false;
      if (estilo::opcion(et, sel.tipo == Seleccion::Sala && sel.indice == int(i), zona, nullptr, der, &doble)) sel = {Seleccion::Sala, int(i)};
      if (doble) { sel = {Seleccion::Sala, int(i)}; encuadrar(); }
      ImGui::PopID();
    }
    ImGui::EndChild();
  }

  void panelObjetos() {
    if (mapaActual < 0) { ImGui::TextColored(estilo::kApagado, "Sin mapa."); return; }
    if (!mapa.errorObjetos.empty()) { ImGui::TextColored(ImVec4(1, .5f, .4f, 1), "No se pudo leer el .BIN:\n%s", mapa.errorObjetos.c_str()); return; }
    if (const int fuera = copia.abierta ? cuantosFuera() : 0) {
      char t[80];
      std::snprintf(t, sizeof t, "No sale en partida (%d)", fuera);
      if (ImGui::Checkbox(t, &capas.delJuego)) soltarOcultos();
      if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Cosas del mapa original que no aparecen en una partida multijugador:\nenemigos, flechas, maletines, dianas, inicios, reapariciones y puntos lógicos.\nNo hace falta quitarlas.");
      ImGui::Separator();
    }

    int visibles[int(Categoria::Cuantas)]{};
    for (const auto& o : mapa.objetos) if (!ocultoPorCopia(o)) ++visibles[int(o.cat)];
    for (int c = 0; c < int(Categoria::Cuantas); ++c) {
      const int n = visibles[c];
      if (!n) continue;
      const auto col = colorCategoria(Categoria(c));
      ImGui::PushStyleColor(ImGuiCol_CheckMark, ImVec4(col[0] / 255.f, col[1] / 255.f, col[2] / 255.f, 1));
      char t[80];
      std::snprintf(t, sizeof t, "%s (%d)", nombreCategoria(Categoria(c)), n);
      ImGui::Checkbox(t, &capas.categoria[c]);
      ImGui::PopStyleColor();
    }
    ImGui::Separator();
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##filtro_obj", "Buscar (modelo, número, clase)", filtroObjBuf, sizeof filtroObjBuf);
    std::string f = filtroObjBuf;
    std::transform(f.begin(), f.end(), f.begin(), ::toupper);
    ImGui::BeginChild("##lista_obj");
    const ImGuiID zona = ImGui::GetID("cursor_obj");
    for (int c = 0; c < int(Categoria::Cuantas); ++c) {
      if (!visibles[c]) continue;
      ImGui::Spacing();
      estilo::titulo(nombreCategoria(Categoria(c)));
      const auto col = colorCategoria(Categoria(c));
      const ImVec4 ic(col[0] / 255.f, col[1] / 255.f, col[2] / 255.f, capas.categoria[c] ? 1.f : 0.3f);
      for (const auto& o : mapa.objetos) {
        if (int(o.cat) != c || ocultoPorCopia(o)) continue;
        char et[96], der[48];
        std::snprintf(et, sizeof et, "%03d  %s", o.indice, o.modelo.empty() ? "(sin modelo)" : o.modelo.c_str());
        const bool esp = esEspecial(o), mun = esMunicion(o);
        const auto ce = colorObjeto(o);
        const ImVec4 icEsp(ce[0] / 255.f, ce[1] / 255.f, ce[2] / 255.f, ic.w);
        if (esp || mun) std::snprintf(der, sizeof der, "%s", esp ? "especial" : "munición"); else std::snprintf(der, sizeof der, "clase %u", o.tipo);
        if (!f.empty()) {
          std::string a = std::string(et) + " " + der;
          std::transform(a.begin(), a.end(), a.begin(), ::toupper);
          if (a.find(f) == std::string::npos) continue;
        }
        bool doble = false;
        if (estilo::opcion(et, sel.tipo == Seleccion::Objeto && sel.indice == o.indice, zona, esp || mun ? &icEsp : &ic, der, &doble)) sel = {Seleccion::Objeto, o.indice};
        if (doble) { sel = {Seleccion::Objeto, o.indice}; encuadrar(); }
      }
    }
    ImGui::EndChild();
  }

  void panelPropiedades() {
    if (mapaActual < 0) { estilo::titulo("Propiedades"); ImGui::TextColored(estilo::kApagado, "Sin mapa."); return; }
    const auto& em = mapas[std::size_t(mapaActual)];
    estilo::titulo(em.nombre.empty() ? em.codigo.c_str() : em.nombre.c_str());
    estilo::dato("Archivo", "%s", mapa.ruta.c_str());
    const char* tipo = mapa.tipo == TipoMapa::Minijuego ? "arena del minijuego" : mapa.tipo == TipoMapa::DosJugadores ? "mapa de 2 jugadores"
                       : mapa.tipo == TipoMapa::UnJugador ? "misión de 1 jugador" : "otro";
    estilo::dato("Tipo", "%s", tipo);
    if (mapa.datModo >= 0) estilo::dato(".DAT byte 11", "%02x", mapa.datModo);
    estilo::dato("Salas", "%zu  (%s triángulos)", mapa.salas.size(), fmtMiles(mapa.triangulosSalas).c_str());
    estilo::dato("Objetos", "%zu  (%zu clases)", mapa.objetos.size(), mapa.clases.size());
    if (copia.abierta) estilo::dato("Salidas", "%zu", copia.salidas.size());
    if (!copia.abierta || capas.delJuego) estilo::dato("Inicios", "%d", mapa.contar(Categoria::Salida));
    if ((!copia.abierta || capas.delJuego) && mapa.contar(Categoria::Reaparicion)) estilo::dato("Reapariciones", "%d", mapa.contar(Categoria::Reaparicion));
    estilo::dato("Cajas de armas", "%d", mapa.contar(Categoria::CajaArmas));
    if (mapa.tipo == TipoMapa::Minijuego || mapa.tipo == TipoMapa::DosJugadores) estilo::dato("Armas sueltas", "%d", mapa.contar(Categoria::ArmaSuelta));
    estilo::dato("Tamaño", "%.0f x %.0f x %.0f", mapa.mx[0] - mapa.mn[0], mapa.mx[1] - mapa.mn[1], mapa.mx[2] - mapa.mn[2]);
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    if (herr == Herramienta::Piezas) {
      if (carasSel.empty()) { estilo::titulo("Nada elegido"); nota(estilo::kApagado, "Haz clic en una pieza del mapa para quitarla, hacerla atravesable o invisible."); }
      else propiedadesPiezas();
    }
    else if (sel.tipo == Seleccion::Muro && sel.indice < int(mapa.geo.muros.size())) propiedadesMuro(sel.indice);
    else if (sel.tipo == Seleccion::Sala) propiedadesSala(mapa.salas[std::size_t(sel.indice)]);
    else if (sel.tipo == Seleccion::SalidaLinea && sel.indice < int(copia.salidas.size())) propiedadesSalida(sel.indice);
    else if (sel.tipo == Seleccion::Objeto) propiedadesObjeto(mapa.objetos[std::size_t(sel.indice)]);
    else {
      estilo::titulo("Nada elegido");
      nota(estilo::kApagado, "Haz clic en una sala o en un objeto (o en su rombo de color) para ver sus datos.");
      ImGui::Spacing();
      estilo::titulo("Clases de este nivel");
      if (ImGui::BeginTable("clases", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_ScrollY, ImVec2(0, 0))) {
        ImGui::TableSetupColumn("n");
        ImGui::TableSetupColumn("id");
        ImGui::TableSetupColumn("modelo", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("usos");
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableHeadersRow();
        for (std::size_t i = 0; i < mapa.clases.size(); ++i) {
          const auto& c = mapa.clases[i];
          ImGui::TableNextRow();
          ImGui::TableNextColumn(); ImGui::Text("%zu", i);
          ImGui::TableNextColumn(); ImGui::Text("%02x", c.claseId);
          ImGui::TableNextColumn(); ImGui::TextUnformatted(c.modelo.empty() ? "-" : c.modelo.c_str());
          ImGui::TableNextColumn(); ImGui::Text("%d", c.usos);
        }
        ImGui::EndTable();
      }
    }
  }

  void propiedadesSala(const Sala& s) {
    char t[96];
    std::snprintf(t, sizeof t, "Sala %d", s.indice);
    estilo::titulo(t);
    estilo::dato("Nombre", "%s", s.nombre.c_str());
    estilo::dato("Tamaño EMD", "%s bytes", fmtMiles(long(s.bytes)).c_str());
    if (copia.abierta && copia.binPropio) estilo::dato("Quedan en la sala", "%td bytes", std::max<std::ptrdiff_t>(0, planificarZonas(mapa).hueco(s.indice)));
    estilo::dato("Banderas", "%08x", s.flags);
    estilo::dato("Texturas", "banco %d (%s)", s.banco, s.banco ? "VRAM1.HOG" : "VRAM.HOG");
    estilo::dato("Secciones", "%d", s.secciones);
    estilo::dato("Vértices", "%d", s.vertices);
    estilo::dato("Polígonos", "%d (%d sin dibujar)", s.poligonos, s.sinDibujar);
    estilo::dato("Triángulos", "%d", s.triangulos);

    estilo::dato("Mínimo", "%.0f, %.0f, %.0f", s.caja[0], -s.caja[4], s.caja[2]);
    estilo::dato("Máximo", "%.0f, %.0f, %.0f", s.caja[3], -s.caja[1], s.caja[5]);
    ImGui::Spacing();
    bool oculta = salaOculta[std::size_t(s.indice)];
    if (ImGui::Checkbox("Ocultar en el editor", &oculta)) salaOculta[std::size_t(s.indice)] = oculta;
    ImGui::SameLine();
    if (ImGui::Button("Encuadrar (F)")) encuadrar();
    ImGui::Spacing();
    if (copia.abierta && copia.binPropio) {
      estilo::titulo("Cambiar la sala entera");
      const std::int32_t c0 = mapa.primeraCara[std::size_t(s.indice)], c1 = mapa.primeraCara[std::size_t(s.indice) + 1];
      botonesEstado(expandir(mapa, c0 < c1 ? c0 : -1, Alcance::Sala));
      nota(estilo::kMuyApagado, "Sus objetos no se quitan. Cierra los pasos con muros invisibles.");
      ImGui::Spacing();
    }
    std::snprintf(t, sizeof t, "Objetos de la sala (%zu)", s.objetos.size());
    estilo::titulo(t);
    ImGui::TextColored(estilo::kApagado, "Lista del .BIN: los objetos que el juego\ncarga con esta sala.");
    ImGui::BeginChild("##obj_sala");
    const ImGuiID zona = ImGui::GetID("cursor_obj_sala");
    for (auto oi : s.objetos) {
      if (oi >= mapa.objetos.size()) continue;
      const auto& o = mapa.objetos[oi];
      const auto col = colorCategoria(o.cat);
      const ImVec4 ic(col[0] / 255.f, col[1] / 255.f, col[2] / 255.f, 1.f);
      char et[96];
      std::snprintf(et, sizeof et, "%03d  %s", o.indice, o.modelo.empty() ? nombreCategoria(o.cat) : o.modelo.c_str());
      bool doble = false;
      if (estilo::opcion(et, false, zona, &ic, nullptr, &doble)) sel = {Seleccion::Objeto, o.indice};
      if (doble) { sel = {Seleccion::Objeto, o.indice}; encuadrar(); }
    }
    ImGui::EndChild();
  }

  void propiedadesObjeto(const Objeto& o) {
    char t[96];
    std::snprintf(t, sizeof t, "Objeto %d", o.indice);
    estilo::titulo(t);
    const auto col = colorObjeto(o);
    ImGui::TextColored(ImVec4(col[0] / 255.f, col[1] / 255.f, col[2] / 255.f, 1), "%s", nombreCategoria(o.cat));
    if (objetoEditable(o) && esDecorado(o)) edicionDecorado(o.indice);
    else if (objetoEditable(o) && !edicionObjeto(o.indice)) return;
    estilo::dato("Modelo", "%s", o.modelo.empty() ? "(ninguno)" : o.modelo.c_str());
    if (!o.modelo2.empty()) estilo::dato("Modelo 2", "%s", o.modelo2.c_str());
    estilo::dato("Dibujado con", "%s", o.fuenteModelo.empty() ? "marcador" : o.fuenteModelo.c_str());
    const char* nc = nombreClase(o.claseId);
    estilo::dato("Clase", "%u (id %02x%s%s)", o.tipo, o.claseId, nc ? ", " : "", nc ? nc : "");
    estilo::dato("Banderas clase", "%04x", o.claseFlags);
    ImGui::Spacing();
    estilo::titulo("Posición (juego, y arriba)");
    estilo::dato("X", "%d", o.pos[0]);
    estilo::dato("Y", "%d", o.pos[1]);
    estilo::dato("Z", "%d", o.pos[2]);
    estilo::dato("Rumbo", "%.1f°  (%d de 4096)", o.rumbo * 180.0 / kPi, int(std::lround(std::fmod(o.rumbo / (2 * kPi) * 4096.0 + 8192.0, 4096.0))));
    if (ImGui::Button("Copiar posición")) {
      char b[96];
      std::snprintf(b, sizeof b, "{%d, %d, %d}", o.pos[0], o.pos[1], o.pos[2]);
      ImGui::SetClipboardText(b);
      avisar(std::string("Copiado: ") + b);
    }
    ImGui::SameLine();
    if (ImGui::Button("Encuadrar (F)")) encuadrar();
    ImGui::Spacing();
    estilo::titulo("Datos");
    if (o.cat == Categoria::CajaArmas || o.cat == Categoria::ArmaSuelta) estilo::dato("Contenido +24", "%#x  %s", o.palabras[9], nombreContenido(o.palabras[9], o.cat == Categoria::CajaArmas).c_str());
    estilo::dato("Etiqueta +30", "%08x", o.palabras[12]);
    estilo::dato("+38", "%08x", o.palabras[14]);
    estilo::dato("Vida +3c", "%08x", o.palabras[15]);
    if (!o.salas.empty()) {
      std::string ss;
      for (std::size_t i = 0; i < o.salas.size(); ++i) ss += (i ? ", " : "") + std::to_string(o.salas[i]);
      estilo::dato("Salas", "%s", ss.c_str());
      ImGui::SameLine();
      if (ImGui::SmallButton("ir")) { sel = {Seleccion::Sala, o.salas[0]}; encuadrar(); return; }
    } else estilo::dato("Salas", "ninguna");
    ImGui::Spacing();
    estilo::titulo("Registro de 76 bytes");
    if (estilo::g_letraMono) ImGui::PushFont(estilo::g_letraMono);
    static const char* campos[19] = {"clase", "giro", "giro", "giro", "giro", "giro/caca", "x", "y", "z", "dato", "", "ruta", "etiqueta", "", "tipo", "vida", "", "", ""};
    for (int k = 0; k < 19; ++k) {
      ImGui::TextColored(estilo::kApagado, "+%02x", k * 4);
      ImGui::SameLine();
      ImGui::Text("%08x", o.palabras[k]);
      if (campos[k][0]) { ImGui::SameLine(); ImGui::TextColored(estilo::kMuyApagado, "%s", campos[k]); }
    }
    if (estilo::g_letraMono) ImGui::PopFont();
  }

  void barraEstado() {
    const double now = ImGui::GetTime();
    if (!aviso.empty() && now - avisoT < 6) {
      ImGui::TextColored(ImVec4(1.0f, 0.82f, 0.45f, 1), "%s", aviso.c_str());
      return;
    }

    ImGui::TextColored(estilo::kApagado, "Cámara");
    ImGui::SameLine();
    ImGui::Text("%.0f, %.0f, %.0f", cam.pos[0], -cam.pos[1], cam.pos[2]);
    ImGui::SameLine(0, 24);
    if (encima.tipo == Seleccion::Sala) { ImGui::TextColored(estilo::kApagado, "Bajo el ratón"); ImGui::SameLine(); ImGui::Text("sala %d (%s)", encima.indice, mapa.salas[std::size_t(encima.indice)].nombre.c_str()); }
    else if (encima.tipo == Seleccion::Objeto) {
      const auto& o = mapa.objetos[std::size_t(encima.indice)];
      ImGui::TextColored(estilo::kApagado, "Bajo el ratón");
      ImGui::SameLine();
      ImGui::Text("objeto %d  %s  (%s)%s", o.indice, o.modelo.empty() ? "-" : o.modelo.c_str(), nombreCategoria(o.cat), o.quitado ? "  quitado" : "");
    }
    else if (encima.tipo == Seleccion::SalidaLinea && encima.indice < int(copia.salidas.size())) {
      const auto& s = copia.salidas[std::size_t(encima.indice)];
      ImGui::TextColored(estilo::kApagado, "Bajo el ratón");
      ImGui::SameLine();
      ImGui::Text("salida %d  (%d, %d, %d)", encima.indice + 1, s.p[0], s.p[1], s.p[2]);
    }
    else if (encima.tipo == Seleccion::Muro && encima.indice < int(mapa.geo.muros.size())) {
      ImGui::TextColored(estilo::kApagado, "Bajo el ratón");
      ImGui::SameLine();
      const auto& w = mapa.geo.muros[std::size_t(encima.indice)];
      ImGui::Text("%s %s %d", w.caja ? "caja" : "muro", aspectoMuro(w), encima.indice + 1);
    }
    if (herr == Herramienta::Piezas && caraEncima >= 0) {
      const auto& c = mapa.caras[std::size_t(caraEncima)];
      ImGui::TextColored(estilo::kApagado, "Bajo el ratón");
      ImGui::SameLine();
      ImGui::Text("sala %d, sección %d, cara %d: %s  (%zu caras)", c.sala, c.sec, c.pol, nombreEstado(mapa.estado(c)), carasEncima.size());
    }
    if (hayFantasma && herr != Herramienta::Elegir) {
      ImGui::SameLine(0, 24);
      ImGui::TextColored(estilo::kApagado, "Poner en");
      ImGui::SameLine();
      ImGui::Text("%.0f, %.0f, %.0f  (sala %d)", fantasma[0], -fantasma[1], fantasma[2], salaFantasma);
    }
    const char* ay = copia.abierta ? "Clic: elegir   Arrastrar: mover   5 6 7 8: poner cosas   9: piezas   0: muro   R: girar   Supr: borrar   Ctrl+Z: deshacer   Ctrl+S: guardar   F1: ayuda"
                                   : "Clic: elegir   Clic dcho + WASD/QE: volar   Rueda: acercar   Clic central: desplazar   Alt+clic: orbitar   F: encuadrar   F1: ayuda";

    const float w = ImGui::CalcTextSize(ay).x;
    const float finIzq = ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x;
    const float x = ImGui::GetWindowWidth() - w - 12;
    if (x > finIzq + 30) {
      ImGui::SameLine(x);
      ImGui::TextColored(estilo::kMuyApagado, "%s", ay);
    }
  }

  void ventanasEmergentes() {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const ImVec2 c(vp->Pos.x + vp->Size.x * 0.5f, vp->Pos.y + vp->Size.y * 0.5f);
    if (verAyuda) {
      estilo::crecer(c, ImVec2(640, 780), ayudaAbierta);
      if (ImGui::Begin("Controles del editor", &verAyuda, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings)) {
        struct L { const char* k; const char* d; };
        auto tabla = [](const char* t, std::initializer_list<L> ls) {
          estilo::titulo(t);
          for (const auto& l : ls) { ImGui::TextColored(estilo::kElegido, "%s", l.k); ImGui::SameLine(200); ImGui::TextColored(estilo::kApagado, "%s", l.d); }
          ImGui::Spacing();
        };
        tabla("Cámara", {{"Clic derecho + ratón", "mirar"}, {"Clic derecho + W A S D", "volar"}, {"Clic derecho + Q / E", "bajar / subir"},
                         {"Mayús / Ctrl", "más rápido / más lento"}, {"Rueda", "acercar / alejar"}, {"Clic dcho + rueda", "velocidad de vuelo"},
                         {"Clic central", "desplazar"}, {"Alt + clic izquierdo", "orbitar"}, {"F", "encuadrar la selección"},
                         {"Inicio  /  T", "vista general  /  desde arriba"}});
        tabla("Selección", {{"Clic izquierdo", "elegir sala u objeto"}, {"Doble clic", "elegir y encuadrar"}, {"Esc", "no elegir nada"},
                            {"H", "aislar la selección"}});
        tabla("Copia multijugador", {{"Arrastrar (clic izdo.)", "mover una salida, caja o arma por el suelo"}, {"5  6  7  8", "poner salida, caja, arma, chaleco"},
                                 {"Mayús + clic", "poner varias seguidas"}, {"Pulsar y arrastrar", "poner algo eligiendo hacia dónde mira"},
                                 {"Punta de la flecha", "arrastrarla: girar lo elegido (Ctrl: de 45 en 45)"}, {"R  /  Mayús+R", "girar 45° / -45° lo elegido o lo que se pone"}, {"Supr", "borrar"},
                                 {"9", "elegir piezas del mapa (Mayús+clic: sumar)"}, {"0  /  N  /  M", "muro invisible / negro / con textura"}, {"B", "caja: invisible, negra o con textura"},
                                 {"Ctrl+Z  /  Ctrl+Y", "deshacer / rehacer"}, {"Ctrl+S", "guardar la copia"}});
        tabla("Vista", {{"1 2 3 4", "salas, objetos, marcadores, nombres"}, {"Z  X  C", "alambre, sin texturas, caras traseras"},
                        {"I", "colisiones invisibles del juego"}, {"RePág / AvPág", "mapa anterior / siguiente"}, {"F12", "capturar imagen"}});
      }
      ImGui::End();
    }
    if (verArchivos && mapaActual >= 0) {
      estilo::crecer(c, ImVec2(560, 560), archivosAbierta);
      if (ImGui::Begin("Archivos del FOG", &verArchivos, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::TextColored(estilo::kApagado, "%s: %zu archivos", mapa.ruta.c_str(), mapa.archivos.size());
        if (ImGui::BeginTable("arch", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY, ImVec2(0, 300))) {
          ImGui::TableSetupColumn("Nombre", ImGuiTableColumnFlags_WidthStretch);
          ImGui::TableSetupColumn("Bytes");
          ImGui::TableSetupColumn("Sector");
          ImGui::TableSetupColumn("Sectores");
          ImGui::TableSetupScrollFreeze(0, 1);
          ImGui::TableHeadersRow();
          for (const auto& a : mapa.archivos) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn(); ImGui::TextUnformatted(a.nombre.c_str());
            ImGui::TableNextColumn(); ImGui::TextUnformatted(fmtMiles(long(a.bytes)).c_str());
            ImGui::TableNextColumn(); ImGui::Text("%u", a.sector);
            ImGui::TableNextColumn(); ImGui::Text("%u", a.sectores);
          }
          ImGui::EndTable();
        }
        estilo::titulo("Cabecera del .BIN");
        if (estilo::g_letraMono) ImGui::PushFont(estilo::g_letraMono);
        for (int k = 0; k < 12; ++k) {
          ImGui::TextColored(estilo::kApagado, "+%02x", k * 4); ImGui::SameLine(); ImGui::Text("%08x", mapa.binCabecera[k]);
          if (k % 3 != 2) ImGui::SameLine(0, 18);
        }
        if (!mapa.dat.empty()) {
          estilo::titulo("Comienzo del .DAT");
          std::string h;
          for (std::size_t i = 0; i < std::min<std::size_t>(32, mapa.dat.size()); ++i) { char b[4]; std::snprintf(b, sizeof b, "%02x ", mapa.dat[i]); h += b; if (i == 15) h += "\n"; }
          ImGui::TextUnformatted(h.c_str());
        }
        if (estilo::g_letraMono) ImGui::PopFont();
      }
      ImGui::End();
    }
    if (preguntarGuardar) {
      estilo::crecer(c, ImVec2(460, 170), preguntaAbierta);
      bool abierta = true;
      if (ImGui::Begin("Cambios sin guardar", &abierta, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::TextColored(estilo::kApagado, "La copia multijugador de %s tiene cambios sin guardar.", copia.codigo.c_str());
        ImGui::Spacing(); ImGui::Spacing();
        auto hacer = [&] { preguntarGuardar = false; auto f = std::move(accionPendiente); accionPendiente = nullptr; if (f) f(); };
        if (ImGui::Button("Guardar", ImVec2(130, 0))) { if (guardarCopia()) hacer(); }
        ImGui::SameLine();
        if (ImGui::Button("No guardar", ImVec2(130, 0))) { copia.cambios = false; hacer(); }
        ImGui::SameLine();
        if (ImGui::Button("Cancelar", ImVec2(130, 0))) { preguntarGuardar = false; accionPendiente = nullptr; }
      }
      ImGui::End();
      if (!abierta) { preguntarGuardar = false; accionPendiente = nullptr; }
    }
    if (verLimpiar && !copia.abierta) verLimpiar = false;
    if (verLimpiar) {
      estilo::crecer(c, ImVec2(ImGui::GetFontSize() * 20, ImGui::GetFontSize() * 11 + 120), limpiarAbierta);
      if (ImGui::Begin("Limpiar mapa", &verLimpiar, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::TextColored(estilo::kApagado, "Qué se quita de la copia multijugador de %s:", copia.codigo.c_str());
        ImGui::Spacing();
        const int n[3] = {int(copia.salidas.size()), mapa.contar(Categoria::CajaArmas), mapa.contar(Categoria::ArmaSuelta)};
        const char* nombres[3] = {"Salidas (puntos de spawn)", "Cajas de armas", "Armas y chalecos sueltos"};
        bool* marcas[3] = {&quitarSalidas, &quitarCajas, &quitarArmas};
        int total = 0;
        for (int k = 0; k < 3; ++k) {
          char et[64], num[16];
          std::snprintf(et, sizeof et, "%s##limpiar%d", nombres[k], k);
          std::snprintf(num, sizeof num, "%d", n[k]);
          bool nada = false;
          ImGui::BeginDisabled(!n[k]);
          ImGui::Checkbox(et, n[k] ? marcas[k] : &nada);
          ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - ImGui::CalcTextSize(num).x);
          ImGui::AlignTextToFramePadding();
          ImGui::TextColored(estilo::kElegido, "%s", num);
          ImGui::EndDisabled();
          if (*marcas[k]) total += n[k];
        }
        ImGui::Spacing();
        nota(estilo::kApagado, "Las piezas, los muros y los demás objetos del mapa no cambian. Se deshace con Ctrl+Z y no se guarda hasta que guardes la copia.");
        ImGui::Spacing(); ImGui::Spacing();
        ImGui::BeginDisabled(!total);
        if (ImGui::Button("Limpiar", ImVec2(130, 0))) { limpiar(quitarSalidas, quitarCajas, quitarArmas); verLimpiar = false; }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Cancelar", ImVec2(130, 0))) verLimpiar = false;
      }
      ImGui::End();
    }
    if (verAcercaDe) {
      estilo::crecer(c, ImVec2(520, 280), acercaAbierta);
      if (ImGui::Begin("Acerca del editor", &verAcercaDe, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings)) {
        estilo::titulo("Editor de mapas de Syphon Filter 3");
        ImGui::TextColored(estilo::kApagado, "Fase 1: visor de mapas (salas, objetos, selección).");
        ImGui::TextColored(estilo::kApagado, "Fase 2: copias multijugador (salidas, cajas y armas).");
        ImGui::TextColored(estilo::kApagado, "Fase 3: piezas, salas y muros invisibles.");
        ImGui::TextColored(estilo::kApagado, "Próxima fase: mapas nuevos desde misiones de un jugador.");
        ImGui::Spacing();
        estilo::dato("Disco", "%s", fs::path(rutaDisco).filename().string().c_str());
        estilo::dato("Mapas", "%zu", mapas.size());
        ImGui::Spacing();
        ImGui::TextColored(estilo::kMuyApagado, "Interfaz: Dear ImGui (licencia MIT). Ventana: SDL2.");
      }
      ImGui::End();
    }
  }

  bool salir = false, pedirCaptura = false;

  void evento(const SDL_Event& e) {
    ImGuiIO& io = ImGui::GetIO();
    if (e.type == SDL_QUIT) conPermiso([this] { salir = true; });
    if (e.type == SDL_KEYDOWN && !e.key.repeat && !io.WantTextInput) {
      const bool enVista = !io.WantCaptureKeyboard || mirando;
      if (verLimpiar && e.key.keysym.sym == SDLK_ESCAPE) { verLimpiar = false; return; }
      switch (e.key.keysym.sym) {
        case SDLK_F1: verAyuda = !verAyuda; ayudaAbierta = ImGui::GetTime(); break;
        case SDLK_F12: pedirCaptura = true; break;
        case SDLK_PAGEDOWN: conPermiso([this] { siguienteMapa(+1); }); break;
        case SDLK_PAGEUP: conPermiso([this] { siguienteMapa(-1); }); break;
        default: break;
      }
      const bool ctrl = (SDL_GetModState() & KMOD_CTRL) != 0, mayus = (SDL_GetModState() & KMOD_SHIFT) != 0;
      if (copia.abierta && ctrl) switch (e.key.keysym.sym) {
          case SDLK_s: guardarCopia(); return;
          case SDLK_z: if (mayus) rehacer(); else deshacer(); return;
          case SDLK_y: rehacer(); return;
          default: break;
        }
      if (copia.abierta && enVista && !mirando && !ctrl) switch (e.key.keysym.sym) {
          case SDLK_ESCAPE:
            if (cogiendo) { cogiendo = false; return; }
            if (apuntando) { apuntando = false; return; }
            if (hayPrimero) { hayPrimero = false; return; }
            if (herr == Herramienta::Piezas && !carasSel.empty()) { carasSel.clear(); return; }
            if (herr != Herramienta::Elegir) { ponerHerramienta(Herramienta::Elegir); return; }
            break;
          case SDLK_DELETE: borrarSeleccion(); return;
          case SDLK_r:
            if (herr == Herramienta::Elegir) girarSeleccion(mayus ? -512 : 512);
            else if (herr != Herramienta::Piezas && !esPared(herr)) girarNuevo(mayus ? -512 : 512);
            return;
          case SDLK_5: ponerHerramienta(Herramienta::Salida); return;
          case SDLK_6: if (copia.binPropio) ponerHerramienta(Herramienta::Caja); return;
          case SDLK_7: if (copia.binPropio) ponerHerramienta(Herramienta::Arma); return;
          case SDLK_8: if (copia.binPropio) ponerHerramienta(Herramienta::Chaleco); return;
          case SDLK_9: if (copia.binPropio) ponerHerramienta(Herramienta::Piezas); return;
          case SDLK_0: if (copia.binPropio) ponerHerramienta(Herramienta::Muro); return;
          case SDLK_n: if (copia.binPropio) ponerHerramienta(Herramienta::MuroNegro); return;
          case SDLK_m: if (copia.binPropio) ponerHerramienta(Herramienta::MuroTextura); return;
          case SDLK_b: if (copia.binPropio) ponerHerramienta(Herramienta::CajaMuro); return;
          default: break;
        }
      if (enVista && !mirando) switch (e.key.keysym.sym) {
          case SDLK_ESCAPE: sel = {}; soloSeleccion = false; break;
          case SDLK_f: encuadrar(); break;
          case SDLK_HOME: cam.vistaGeneral(mapa.mn, mapa.mx, true); break;
          case SDLK_t: vistaArriba(); break;
          case SDLK_h: soloSeleccion = !soloSeleccion; break;
          case SDLK_i: capas.invisibles = !capas.invisibles; break;
          case SDLK_z: capas.alambre = !capas.alambre; break;
          case SDLK_x: capas.sinTextura = !capas.sinTextura; break;
          case SDLK_c: capas.carasTraseras = !capas.carasTraseras; break;
          case SDLK_1: capas.salas = !capas.salas; break;
          case SDLK_2: capas.objetos = !capas.objetos; break;
          case SDLK_3: capas.marcadores = !capas.marcadores; break;
          case SDLK_4: capas.etiquetas = !capas.etiquetas; break;
          default: break;
        }
    }

    int rmx = 0, rmy = 0;
    SDL_GetMouseState(&rmx, &rmy);
    const bool sobreVista = !io.WantCaptureMouse && enVista3D(rmx, rmy);
    if (e.type == SDL_MOUSEBUTTONDOWN && sobreVista) {
      const bool alt = (SDL_GetModState() & KMOD_ALT) != 0;
      if (e.button.button == SDL_BUTTON_RIGHT) { apuntando = false; mirando = true; SDL_SetRelativeMouseMode(SDL_TRUE); cam.viajando = false; }
      else if (e.button.button == SDL_BUTTON_MIDDLE) { paneando = true; cam.viajando = false; }
      else if (e.button.button == SDL_BUTTON_LEFT && alt) {
        orbitando = true; cam.viajando = false;

        double dist = 0;
        (void)elegir(e.button.x, e.button.y, &dist);
        double o[3], d[3];
        cam.rayo(e.button.x - VX, e.button.y - VY, VW, VH, o, d);
        if (dist < 1e29) for (int k = 0; k < 3; ++k) pivote[k] = o[k] + d[k] * dist;
        else { float c[6]; if (cajaSeleccion(c)) { pivote[0] = (c[0] + c[3]) * .5; pivote[1] = (c[1] + c[4]) * .5; pivote[2] = (c[2] + c[5]) * .5; }
               else for (int k = 0; k < 3; ++k) pivote[k] = o[k] + d[k] * 2000; }
      } else if (e.button.button == SDL_BUTTON_LEFT && copia.abierta && cogiendo) {
        cogerTextura(e.button.x, e.button.y);
      } else if (e.button.button == SDL_BUTTON_LEFT && copia.abierta && herr == Herramienta::Piezas) {
        clicPiezas(e.button.x, e.button.y, (SDL_GetModState() & KMOD_SHIFT) != 0);
      } else if (e.button.button == SDL_BUTTON_LEFT && copia.abierta && esMuro(herr)) {
        double hit[3]; int sala = -1;
        if (tipoNuevo() == 2 && pielNueva.w == 0) avisar("Elige antes una textura en el panel.");
        else if (!puntoMuro(e.button.x, e.button.y, hit, sala)) avisar("Ahí no hay suelo: haz clic sobre la geometría del mapa.");
        else if (!hayPrimero) { std::memcpy(primero, hit, sizeof primero); hayPrimero = true; }
        else if (anadirMuro(primero, hit, herr == Herramienta::CajaMuro)) {
          if (SDL_GetModState() & KMOD_SHIFT) { hayPrimero = esPared(herr); std::memcpy(primero, hit, sizeof primero); }
          else ponerHerramienta(Herramienta::Elegir);
        }
      } else if (e.button.button == SDL_BUTTON_LEFT && copia.abierta && herr != Herramienta::Elegir) {

        if (!pulsarPoner(e.button.x, e.button.y)) avisar("Ahí no hay suelo: haz clic sobre la geometría del mapa.");
      } else if (e.button.button == SDL_BUTTON_LEFT && enTirador(e.button.x, e.button.y)) {
        girando = true; giroGuardado = false;
      } else if (e.button.button == SDL_BUTTON_LEFT) {
        sel = elegir(e.button.x, e.button.y);
        altoDe = -1;
        if (e.button.clicks >= 2 && sel.tipo != Seleccion::Nada) encuadrar();

        if (selEditable() && e.button.clicks < 2) { arrastrando = true; arrastreGuardado = false; arrastreDesde[0] = e.button.x; arrastreDesde[1] = e.button.y; }

      }
    }
    if (e.type == SDL_MOUSEBUTTONUP) {
      if (e.button.button == SDL_BUTTON_RIGHT && mirando) { mirando = false; SDL_SetRelativeMouseMode(SDL_FALSE); }
      if (e.button.button == SDL_BUTTON_MIDDLE) paneando = false;
      if (e.button.button == SDL_BUTTON_LEFT) { orbitando = false; arrastrando = false; soltarGesto((SDL_GetModState() & KMOD_SHIFT) != 0); }
    }
    if (e.type == SDL_MOUSEMOTION) {
      if (apuntando || girando) { moverGesto(e.motion.x, e.motion.y, (SDL_GetModState() & KMOD_CTRL) != 0); return; }
      if (arrastrando && selEditable()) {
        if (!arrastreGuardado && std::hypot(e.motion.x - arrastreDesde[0], e.motion.y - arrastreDesde[1]) < 5) return;
        double hit[3]; int sala = -1;
        if (sueloBajoRaton(e.motion.x, e.motion.y, hit, sala)) {
          if (!arrastreGuardado) { antesDeCambiar(); arrastreGuardado = true; }
          moverSeleccionA(hit, sala);
        }
        return;
      }
      if (mirando) {
        cam.rumbo += e.motion.xrel * 0.0032;
        cam.cabeceo = std::clamp(cam.cabeceo - e.motion.yrel * 0.0032, -1.56, 1.56);
      } else if (paneando) {
        double f[3], r[3], u[3];
        cam.base(f, r, u);
        const double k = cam.velocidad * 0.0009;
        for (int i = 0; i < 3; ++i) cam.pos[i] += (-r[i] * e.motion.xrel + u[i] * e.motion.yrel) * k;
      } else if (orbitando) {

        const double dx = cam.pos[0] - pivote[0], dy = cam.pos[1] - pivote[1], dz = cam.pos[2] - pivote[2];
        const double dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        cam.rumbo += e.motion.xrel * 0.005;
        cam.cabeceo = std::clamp(cam.cabeceo - e.motion.yrel * 0.005, -1.56, 1.56);
        double f[3], r[3], u[3];
        cam.base(f, r, u);
        for (int k = 0; k < 3; ++k) cam.pos[k] = pivote[k] - f[k] * dist;
      }
    }
    if (e.type == SDL_MOUSEWHEEL && (sobreVista || mirando)) {
      if (mirando) cam.velocidad = std::clamp(cam.velocidad * (e.wheel.y > 0 ? 1.25 : 0.8), 100.0, 60000.0);
      else {
        double f[3], r[3], u[3];
        cam.base(f, r, u);
        cam.viajando = false;

        int mx, my;
        SDL_GetMouseState(&mx, &my);
        double o[3], d[3];
        cam.rayo(mx - VX, my - VY, VW, VH, o, d);
        double dist = 0;
        (void)elegir(mx, my, &dist);
        const double paso = std::clamp(dist < 1e29 ? dist * 0.2 : cam.velocidad * 0.25, 20.0, 20000.0);
        for (int k = 0; k < 3; ++k) cam.pos[k] += d[k] * paso * (e.wheel.y > 0 ? 1 : -1);
      }
    }
  }
  int pestanaPedida = -1;
  double arrastreDesde[2]{};

  void moverCamara(double dt) {
    cam.avanzarViaje(dt);
    if (!mirando) return;
    const Uint8* ks = SDL_GetKeyboardState(nullptr);
    double f[3], r[3], u[3];
    cam.base(f, r, u);
    double v = cam.velocidad * dt;
    if (ks[SDL_SCANCODE_LSHIFT] || ks[SDL_SCANCODE_RSHIFT]) v *= 4;
    if (ks[SDL_SCANCODE_LCTRL] || ks[SDL_SCANCODE_RCTRL]) v *= 0.25;
    auto mv = [&](const double* d, double s) { for (int k = 0; k < 3; ++k) cam.pos[k] += d[k] * s; };
    if (ks[SDL_SCANCODE_W]) mv(f, v);
    if (ks[SDL_SCANCODE_S]) mv(f, -v);
    if (ks[SDL_SCANCODE_D]) mv(r, v);
    if (ks[SDL_SCANCODE_A]) mv(r, -v);
    if (ks[SDL_SCANCODE_E]) cam.pos[1] -= v;
    if (ks[SDL_SCANCODE_Q]) cam.pos[1] += v;
  }

  std::string comprobarSala(const std::uint8_t* e0, const std::uint8_t* e1, std::size_t tabla0, std::size_t tabla1, std::size_t tam1, std::size_t zonas1, int sala) {
    const std::size_t bloque = mapa.dat.size() > 11 ? std::size_t(mapa.dat[11]) * 2048 : tam1;
    const int n0 = seccionesEmd(e0), n1 = seccionesEmd(e1);
    if (n1 < n0 || std::memcmp(e0, e1, 4) != 0 || std::memcmp(e0 + 0x88, e1 + 0x88, 0x18) != 0) return "cabecera de la sala";
    for (int k = n1; k < 31; ++k) if (zr32(e1 + 4 + 4 * k) != 0xffffffffu) return "fin de la tabla de secciones";

    std::vector<std::pair<std::size_t, std::size_t>> piezas{{0, 0xa0}, {tabla1, tabla1 + zonas1}};
    for (int k = 0; k < n1; ++k) { const std::size_t s = zr32(e1 + 4 + 4 * k); if (s % 4 || s + 0x2c > tam1) return "seccion fuera de la sala"; piezas.push_back({s, s + zr32(e1 + s + 0x28)}); }
    const std::size_t luces1 = zr32(e1 + 0x80);
    std::size_t finLuces1 = tam1;
    for (const auto& [i, f] : piezas) if (i > luces1) finLuces1 = std::min(finLuces1, i);
    if (luces1 % 4 || luces1 + 64 > finLuces1) return "tabla de luces fuera de sitio";

    std::vector<std::uint8_t> base(e0, e0 + tabla0);
    fundirSala(mapa, base);
    std::vector<std::vector<bool>> sigue;
    for (int k = 0; k < n0; ++k) {
      const std::uint8_t *s0 = e0 + zr32(e0 + 4 + 4 * k), *s1 = e1 + zr32(e1 + 4 + 4 * k), *b0 = &base[zr32(e0 + 4 + 4 * k)];
      const std::size_t np0 = zr16(s0 + 4), nv0 = zr16(s0 + 6), np1 = zr16(s1 + 4), nv1 = zr16(s1 + 6), v0 = zr32(s0 + 0x24), v1 = zr32(s1 + 0x24), t1 = zr32(s1 + 0x28);
      if (std::memcmp(s0, s1, 4) != 0 || std::memcmp(s0 + 8, s1 + 8, 12) != 0 || std::memcmp(s0 + 0x18, s1 + 0x18, 12) != 0) return "cabecera de una seccion";
      if (!np1 || nv1 > nv0 || v1 < 0x2c + 16 * np1 || t1 < v1 + 8 * nv1 || std::size_t(s1 - e1) + t1 > tam1) return "tamanos de una seccion";
      std::vector<std::size_t> esperan;
      for (std::size_t j = 0; j < np0; ++j) {
        const auto it = mapa.geo.caras.find(std::uint32_t(sala) << 16 | std::uint32_t(k) << 8 | std::uint32_t(j));
        if (it == mapa.geo.caras.end() || it->second != EstadoCara::Quitada) esperan.push_back(j);
      }
      const bool vacia = esperan.empty();
      if (vacia) esperan.push_back(0);
      if (np1 != esperan.size()) return "numero de caras de una seccion";
      sigue.push_back(std::vector<bool>(nv0, np1 == np0));
      std::vector<bool> usado(nv1, np1 == np0);
      std::size_t cuadrados = 0;
      for (std::size_t j = 0; j < np1; ++j) {
        const std::uint8_t *q0 = s0 + 0x2c + 16 * esperan[j], *q1 = s1 + 0x2c + 16 * j;
        const auto it = mapa.geo.caras.find(std::uint32_t(sala) << 16 | std::uint32_t(k) << 8 | std::uint32_t(esperan[j]));
        const std::uint32_t a0 = zr32(q0), a3 = zr32(q0 + 12), c0 = zr32(q1), c3 = zr32(q1 + 12);
        const bool seVe = (c0 & 0x7fffffffu) != 0, choca = c3 != 0;
        const auto e = it == mapa.geo.caras.end() ? EstadoCara::Normal : it->second;
        const bool bien = e == EstadoCara::Normal ? c0 == a0 && c3 == a3 : e == EstadoCara::Quitada ? vacia && !seVe && !choca : e == EstadoCara::Atravesable ? c0 == a0 && !choca && a3 != 0
                          : e == EstadoCara::Invisible ? !seVe && c3 == a3 && choca : c0 == a0 && a3 == 0 && choca;
        if (!bien || (a0 ^ c0) >> 31) return "cara con otro estado";
        const bool cuadrado = q0[3] >> 7;
        cuadrados += cuadrado;
        for (const int i : {4, 5, 6, 8, 9}) if (q0[i] != q1[i] && !(i == 8 && cuadrado)) return "dibujo de una cara";
        const int donde[4] = {7, 10, 11, 8};
        for (int i = 0; i < (cuadrado ? 4 : 3); ++i) {
          const std::size_t x0 = q0[donde[i]] / 2, x1 = q1[donde[i]] / 2;
          if (x0 >= nv0 || x1 >= nv1) return "vertice que no existe";
          const std::uint8_t *p0 = s0 + v0 + 8 * x0, *p1 = s1 + v1 + 8 * x1;
          if (std::memcmp(p0, p1, 6) != 0) return "cara movida";
          sigue.back()[x0] = usado[x1] = true;
          const unsigned d0 = unsigned(zr16(p0 + 6)), d1 = unsigned(zr16(p1 + 6));
          const double l = luzQueQueda(mapa.geo, std::int16_t(zr16(p0)), std::int16_t(zr16(p0 + 2)), std::int16_t(zr16(p0 + 4)));
          for (int q = 0; q < 15; q += 5) if ((d1 >> q & 31) > (d0 >> q & 31)) return "un vertice mas claro que en el disco";
          if ((l >= 1 && d1 != d0) || (l <= 0 && (d1 & 0x7fff)) || d1 != unsigned(zr16(b0 + v0 + 8 * x0 + 6))) return "fundido fuera de sitio";
        }
      }
      if (np1 != np0 && zr32(s1 + 0x14) != cuadrados) return "cuenta de cuadrados";
      if (np1 == np0 && (zr32(s1 + 0x14) != zr32(s0 + 0x14) || nv1 != nv0)) return "seccion entera con otra cuenta";
      if (std::find(usado.begin(), usado.end(), false) != usado.end()) return "vertice que ya no usa nadie";
    }

    std::vector<std::uint8_t> l1(e1, e1 + finLuces1);
    if (l1.size() % 4) l1.resize(l1.size() & ~std::size_t(3));
    const auto la0 = lamparas(base), la1 = lamparas(l1);
    if (la0.size() != la1.size()) return "numero de lamparas";
    std::size_t usoLuces = luces1 + 64;
    for (std::size_t i = 0; i < la0.size(); ++i) {
      if (std::memcmp(&base[zr32(e0 + 0x80) + 4 * i], e1 + luces1 + 4 * i, 2) != 0) return "id de una lampara";
      auto lee = [&](const std::uint8_t* e, const Lampara& l, bool disco) {
        std::vector<std::array<std::int64_t, 3>> v;
        std::size_t q = l.ini;
        if (l.animada) for (; q < l.ini + 16; q += 4) v.push_back({-1, zr32(e + q), 0});
        int sec = -1;
        for (; q < l.fin; q += 4) {
          const std::uint32_t w = zr32(e + q);
          if (w >> 31) { sec = (w & 0xff00u) || (w & 0xff) == 0xff ? -1 : int(w & 0xff); if (sec < 0) v.push_back({-1, w, 0}); continue; }
          if (sec < 0 && !w) continue;
          if (sec < 0 || sec >= n0) { v.push_back({-2, 0, 0}); continue; }
          if (disco && !sigue[std::size_t(sec)][w >> 24]) continue;
          const std::uint8_t* s = e + zr32(e + 4 + 4 * sec);
          if ((w >> 24) >= zr16(s + 6)) { v.push_back({-3, 0, 0}); continue; }
          std::int64_t p = 0;
          std::memcpy(&p, s + zr32(s + 0x24) + 8 * (w >> 24), 6);
          v.push_back({sec, w & 0xffffff, p});
        }
        return v;
      };
      auto fin1 = la1[i];
      if (fin1.animada && i + 1 == la1.size()) {
        std::size_t quita = 0, marcas = 0; int sec = -1; bool alguno = false, habia = false;
        auto cierra = [&] { if (sec >= 0 && habia && !alguno) ++marcas; };
        for (std::size_t q = la0[i].ini + 16; q < la0[i].fin; q += 4) {
          const std::uint32_t w = zr32(&base[q]);
          if (w >> 31) { cierra(); sec = (w & 0xff00u) ? -1 : int(w & 0xff); alguno = habia = false; }
          else if (sec < 0 || sec >= n0) ++quita;
          else { habia = true; if (sigue[std::size_t(sec)][w >> 24]) alguno = true; else ++quita; }
        }
        cierra();
        fin1.fin = std::min(fin1.fin, fin1.ini + (la0[i].fin - la0[i].ini) - 4 * (quita + marcas));
      }
      if (lee(base.data(), la0[i], true) != lee(e1, fin1, false)) return "tabla de luces";
      usoLuces = std::max(usoLuces, fin1.fin);
    }
    piezas.push_back({luces1, usoLuces});
    std::sort(piezas.begin(), piezas.end());
    for (std::size_t i = 0; i < piezas.size(); ++i) {
      if (piezas[i].second > tam1 || (i && piezas[i].first < piezas[i - 1].second)) return "una pieza pisa a otra";
      if (piezas[i].first / bloque != (piezas[i].second - 1) / bloque) return "una pieza entre dos bloques de memoria";
    }

    struct Q { double v[4][3], n[3], uv[3][2]; int nv, tipo; bool choca; int pag, fila; };
    std::vector<Q> qs;
    const auto matNegro = materialNegro(mapa, std::size_t(sala));
    const bool conTextura = std::any_of(mapa.geo.muros.begin(), mapa.geo.muros.end(), [&](const Muro& w) { return w.textura && w.sala == sala; });
    for (int k = n0; k < n1; ++k) {
      const std::size_t pos = zr32(e1 + 4 + 4 * k);
      const std::uint8_t* s = e1 + pos;
      const std::size_t np = s[4] | s[5] << 8, nv = s[6] | s[7] << 8, vo = zr32(s + 0x24), tam = zr32(s + 0x28);
      if (zr32(s) != (std::uint32_t(k) << 16 | 1) || nv > 128 || vo != 0x2c + 16 * np || tam != vo + 8 * nv || pos + tam > tam1) return "cabecera de una seccion de muro";
      std::size_t cuadrados = 0;
      for (std::size_t j = 0; j < np; ++j) cuadrados += s[0x2c + 16 * j + 3] >> 7;
      if (zr32(s + 0x14) != cuadrados) return "cuenta de cuadrados de una seccion de muro";
      auto i16 = [&](std::size_t o) { return double(std::int16_t(s[o] | s[o + 1] << 8)); };
      const double mn[3] = {i16(8), i16(0x10), i16(0xa)}, mx[3] = {i16(0xc), i16(0x12), i16(0xe)};
      for (std::size_t j = 0; j < np; ++j) {
        const std::uint8_t* q = s + 0x2c + 16 * j;
        const std::uint32_t w0 = zr32(q), w1 = zr32(q + 4), w2 = zr32(q + 8);
        const std::size_t ix[4] = {(w1 >> 24) / 2, ((w2 >> 16) & 255) / 2, (w2 >> 24) / 2, (w2 & 255) / 2};
        Q c{};
        c.nv = w0 >> 31 ? 4 : 3;

        bool aOscuras = true;
        for (int i = 0; i < c.nv; ++i) aOscuras = aOscuras && ix[i] < nv && !s[vo + 8 * ix[i] + 6] && !s[vo + 8 * ix[i] + 7];
        c.tipo = (w0 & 0x7fffffffu) == 0 ? 0 : matNegro && w0 == matNegro->w0 && (aOscuras || !conTextura) ? 1 : 2;
        c.choca = zr32(q + 12) != 0;
        if (!c.choca && !c.tipo) return "cara de muro que ni se ve ni choca";
        if (c.tipo == 1 && ((w0 & 0x200000u) || !(w1 >> 16 & 0x80))) return "material de un muro negro";
        if (c.tipo == 2 && (!conTextura || !(w1 >> 16 & 0x80))) return "material de un muro con textura";
        if (c.tipo) {
          c.pag = paginaReal(std::uint16_t(w1 >> 16 & 31), mapa.escenas[std::size_t(sala)]->texturePageMask(), mapa.mascaraVlf) & 31;
          c.fila = w0 >> 22 & 31;
          const int u = w0 & 255, v = w0 >> 8 & 255, du = w2 & 0x800 ? 15 : 31, dv = w2 & 0x100 ? 31 : 63, al = w2 & 0x200 ? du : 0;
          const int cu[3][2] = {{u + al, v}, {u + du - al, v}, {u + al, v + dv}}, tr[3][2] = {{u, v}, {int(w1 & 255), int(w1 >> 8 & 255)}, {int(w2 & 255), int(w2 >> 8 & 255)}};
          for (int i = 0; i < 3; ++i) for (int d = 0; d < 2; ++d) c.uv[i][d] = c.nv == 4 ? cu[i][d] : tr[i][d];
        }
        for (int i = 0; i < c.nv; ++i) {
          if (ix[i] >= nv) return "vertice de muro que no existe";
          const int col = s[vo + 8 * ix[i] + 6] | s[vo + 8 * ix[i] + 7] << 8;
          if (c.tipo == 1 ? col != 0 : c.tipo == 2 ? col > 0x7fff : col != 0x4210 && !conTextura) return "color de un muro";
          for (int d = 0; d < 3; ++d) { c.v[i][d] = i16(vo + 8 * ix[i] + 2 * std::size_t(d)); if (c.v[i][d] < mn[d] || c.v[i][d] > mx[d]) return "vertice de muro fuera de la caja de su seccion"; }
        }
        double l1 = 0, l2 = 0, cr[3], cn = 0, lc = 0;
        for (int d = 0; d < 3; ++d) { l1 += std::pow(c.v[1][d] - c.v[0][d], 2); l2 += std::pow(c.v[2][d] - c.v[0][d], 2); c.n[d] = std::int8_t(q[12 + d]) / 64.0; }
        for (int d = 0; d < 3; ++d) { const int a = (d + 1) % 3, b = (d + 2) % 3; cr[d] = (c.v[1][a] - c.v[0][a]) * (c.v[2][b] - c.v[0][b]) - (c.v[1][b] - c.v[0][b]) * (c.v[2][a] - c.v[0][a]); cn += cr[d] * c.n[d]; lc += cr[d] * cr[d]; }
        if (!c.choca) for (int d = 0; d < 3; ++d) c.n[d] = -cr[d] / std::sqrt(lc);
        const double tope = c.nv == 4 ? 242 : 343;
        if (lc < 1 || (c.choca && (std::sqrt(l1) > tope || std::sqrt(l2) > tope || cn / std::sqrt(lc) > -0.98))) return "cara de muro mal hecha";
        qs.push_back(c);
      }
    }

    int tipo = 0;
    bool choca = true;
    const Piel* piel = nullptr;
    double espera[2]{};
    auto tapa = [&](double x, double y, double z, double nx, double nz) {
      for (const auto& c : qs) {
        if ((tipo == 2 ? c.tipo == 0 : c.tipo != tipo) || c.choca != choca || c.n[0] * nx + c.n[2] * nz < 0.97) continue;
        double d = 0, u = 0, v = 0, uu = 0, vv = 0, uv = 0;
        const double p[3] = {x, y, z};
        for (int k = 0; k < 3; ++k) { const double q = p[k] - c.v[0][k], e1 = c.v[1][k] - c.v[0][k], e2 = c.v[2][k] - c.v[0][k]; d += q * c.n[k]; u += q * e1; v += q * e2; uu += e1 * e1; vv += e2 * e2; uv += e1 * e2; }
        const double det = uu * vv - uv * uv, a = (u * vv - v * uv) / det, b = (v * uu - u * uv) / det, ma = 2 / std::sqrt(uu), mb = 2 / std::sqrt(vv);
        if (std::fabs(d) >= 3 || a < -ma || b < -mb || (c.nv == 4 ? a > 1 + ma || b > 1 + mb : a + b > 1 + std::max(ma, mb))) continue;
        if (tipo == 2) {
          if (c.pag != piel->pag || c.fila != piel->fila) continue;
          bool igual = true;
          for (int k = 0; k < 2; ++k) igual = igual && std::fabs(c.uv[0][k] + (c.uv[1][k] - c.uv[0][k]) * a + (c.uv[2][k] - c.uv[0][k]) * b - espera[k]) < 3;
          if (!igual) continue;
        }
        return true;
      }
      return false;
    };
    for (const auto& w : mapa.geo.muros) {
      if (w.sala != sala) continue;
      choca = w.choca;
      if (w.textura) {
        piel = &w.piel;
        const double arriba = -double(std::max(w.a[1], w.b[1]) + w.alto), abajo = -double(std::min(w.a[1], w.b[1])) + 4, cx = (w.a[0] + w.b[0]) / 2.0, cz = (w.a[2] + w.b[2]) / 2.0;
        const double g = w.giro * kPi / 2048.0, co = std::cos(g), se = std::sin(g);
        for (int lado = 0; lado < (w.caja ? 4 : 2); ++lado) {
          double e[2][2];
          if (w.caja) {
            const double q[4][2] = {{double(std::min(w.a[0], w.b[0])), double(std::min(w.a[2], w.b[2]))}, {double(std::max(w.a[0], w.b[0])), double(std::min(w.a[2], w.b[2]))},
                                    {double(std::max(w.a[0], w.b[0])), double(std::max(w.a[2], w.b[2]))}, {double(std::min(w.a[0], w.b[0])), double(std::max(w.a[2], w.b[2]))}};
            for (int k = 0; k < 2; ++k) { const auto& p = q[(lado + k) & 3]; e[k][0] = cx + co * (p[0] - cx) + se * (p[1] - cz); e[k][1] = cz - se * (p[0] - cx) + co * (p[1] - cz); }
          } else for (int k = 0; k < 2; ++k) { const auto& p = (lado == k) ? w.a : w.b; e[k][0] = p[0]; e[k][1] = p[2]; }
          const double lx = std::abs(w.b[0] - w.a[0]), lz = std::abs(w.b[2] - w.a[2]);
          const int nx = w.caja && lado & 1 ? std::clamp(int(std::lround(w.piel.nx * lz / lx)), 1, kMaxVeces) : w.piel.nx;
          const double L = std::hypot(e[1][0] - e[0][0], e[1][1] - e[0][1]), n[2] = {(e[1][1] - e[0][1]) / L, -(e[1][0] - e[0][0]) / L};
          tipo = !w.caja && lado && w.piel.agujeros ? 0 : 2;
          if (tipo == 0 && !choca) continue;
          for (int i = 0; i < 23; ++i)
            for (int j = 0; j < 17; ++j) {
              const double s = (i + 0.43) / 23, t = (j + 0.57) / 17;
              double p, q;
              aPagina(w.piel.orient, s * nx - std::floor(s * nx), t * w.piel.ny - std::floor(t * w.piel.ny), p, q);
              espera[0] = w.piel.u + p * w.piel.w - 0.5; espera[1] = w.piel.v + q * w.piel.h - 0.5;
              if (tapa(e[0][0] + (e[1][0] - e[0][0]) * s, arriba + (abajo - arriba) * t, e[0][1] + (e[1][1] - e[0][1]) * s, n[0], n[1])) continue;
              const Piel& k = w.piel;
              logf("  %s (%d %d %d)-(%d %d %d) alto %d giro %d: pagina %d paleta %d, %d,%d %dx%d puesta %d, %dx%d veces; lado %d, punto %.2f %.2f, tocaba %.1f %.1f\n", w.caja ? "caja" : "pared", w.a[0], w.a[1], w.a[2], w.b[0], w.b[1], w.b[2],
                   w.alto, w.giro, k.pag, k.fila, k.u, k.v, k.w, k.h, k.orient, k.nx, k.ny, lado, s, t, espera[0], espera[1]);
              return tipo ? "el dibujo de un muro no es el suyo" : "un muro con textura no frena por detras";
            }
        }
        continue;
      }
      tipo = w.negro;
      const double arriba = -double(std::max(w.a[1], w.b[1]) + w.alto), abajo = -double(std::min(w.a[1], w.b[1]));
      const double x0 = w.a[0], z0 = w.a[2], x1 = w.b[0], z1 = w.b[2], cx = (x0 + x1) / 2, cz = (z0 + z1) / 2;
      std::vector<std::array<double, 4>> lados;
      if (!w.caja) lados = {{x0, z0, x1, z1}};
      else {
        lados = {{x0, z0, x1, z0}, {x1, z0, x1, z1}, {x1, z1, x0, z1}, {x0, z1, x0, z0}};
        const double g = w.giro * kPi / 2048.0, c = std::cos(g), q = std::sin(g);
        for (auto& l : lados) l = {cx + c * (l[0] - cx) + q * (l[1] - cz), cz - q * (l[0] - cx) + c * (l[1] - cz), cx + c * (l[2] - cx) + q * (l[3] - cz), cz - q * (l[2] - cx) + c * (l[3] - cz)};
      }
      for (const auto& l : lados)
        for (int i = 0; i <= 20; ++i)
          for (int j = 0; j <= 8; ++j) {
            const double x = l[0] + (l[2] - l[0]) * i / 20, z = l[1] + (l[3] - l[1]) * i / 20, y = arriba + (abajo - arriba) * j / 8, L = std::hypot(l[2] - l[0], l[3] - l[1]);
            double nx = (l[3] - l[1]) / L, nz = -(l[2] - l[0]) / L;
            if (w.caja && nx * ((l[0] + l[2]) / 2 - cx) + nz * ((l[1] + l[3]) / 2 - cz) < 0) { nx = -nx; nz = -nz; }
            if (!tapa(x, y, z, nx, nz) || (!w.caja && !tapa(x, y, z, -nx, -nz))) return "un muro deja un hueco";
          }
    }
    return {};
  }

  bool comprobarZonas(int& zonasObjeto) {
    auto lee = [&](const std::string& n) { std::ifstream f(copia.carpeta / n, std::ios::binary); return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(f), {}); };
    const auto b = lee(copia.codigo + ".BIN"), w = lee("WLDEMD.HOG"), d = lee("DLF.RFF");
    int mal = 0;
    auto no = [&](const char* que, int s, int k) { if (++mal <= 6) logf("  zona mal: %s (sala %d, registro %d)\n", que, s, k); };
    zonasObjeto = 0;
    if (w.size() < mapa.wld.size() || b.size() < 0x40 || d.size() < 0x70) { no("tamano de los archivos", -1, -1); return false; }
    const auto s0 = salasDeWld(mapa.wld), s1 = salasDeWld(w);
    if (s0.size() != s1.size()) { no("numero de salas", -1, -1); return false; }
    const auto plan = planificarZonas(mapa);
    auto clase = [](const std::vector<std::uint8_t>& x, std::uint32_t i) { return rd32(x, rd32(x, 0x1c) + 20 * rd32(x, rd32(x, 0x20) + 76 * i)) & 0xffff; };
    auto objeto = [](const std::vector<std::uint8_t>& x, std::uint32_t i) { return x.data() + rd32(x, 0x20) + 76 * i; };
    const std::uint32_t nobj = rd32(b, 8), total = rd32(b, 0x14);
    std::vector<int> zonasDe(nobj, 0);
    std::map<int, RegZona> porId;
    for (std::size_t s = 0; s < s1.size(); ++s) {
      const auto &a = s0[s], &z = s1[s];
      if (!a.bien || !z.bien || z.tam < a.tam || z.tam > plan.tamTope(int(s)) || z.ini % 2048) { no("sala con otra forma", int(s), -1); continue; }
      if (const auto que = comprobarSala(&mapa.wld[a.ini], &w[z.ini], a.tabla, z.tabla, z.tam, 4 + z.n * kTamZona + a.cola, int(s)); !que.empty()) { no(que.c_str(), int(s), -1); continue; }
      const std::size_t f0 = a.ini + a.tabla + 4 + a.n * kTamZona, f1 = z.ini + z.tabla + 4 + z.n * kTamZona;
      if (a.cola && std::memcmp(&mapa.wld[f0], &w[f1], a.cola) != 0) no("datos de detras de la tabla", int(s), -1);

      std::vector<std::pair<RegZona, std::size_t>> fijas0, fijas1;
      for (int lado = 0; lado < 2; ++lado) {
        const auto& x = lado ? w : mapa.wld; const auto& bb = lado ? b : mapa.bin; const auto& q = lado ? z : a;
        int antes = -1;
        for (std::uint32_t k = 0; k < q.n; ++k) {
          RegZona r; const std::size_t p = q.ini + q.tabla + 4 + k * kTamZona;
          std::memcpy(r.data(), &x[p], kTamZona);
          if (lado && numZona(r) <= antes) no("ids sin orden", int(s), int(k));
          antes = numZona(r);
          const std::uint32_t c = tipoZona(r) == 1 && objetoZona(r) < rd32(bb, 8) ? clase(bb, objetoZona(r)) : 0;
          if (c != 0x47 && c != 0x48) (lado ? fijas1 : fijas0).push_back({r, p});
          if (!lado) continue;
          if (std::uint32_t(numZona(r)) >= total) no("id mayor que +0x14", int(s), int(k));
          const auto [it, nueva] = porId.emplace(numZona(r), r);
          if (!nueva && tipoZona(r) != 2 && it->second != r) no("mismo id con datos distintos", int(s), int(k));
          if (tipoZona(r) != 1) continue;
          if (objetoZona(r) >= nobj) { no("objeto que no existe", int(s), int(k)); continue; }
          ++zonasDe[objetoZona(r)];
          const std::uint8_t* o = objeto(b, objetoZona(r));
          if (c == 0x47 || c == 0x48)
            for (int e = 0; e < 3; ++e) if (std::abs(std::int32_t(zr32(&r[std::size_t(4 + 4 * e)])) - std::int32_t(zr32(o + 0x18 + 4 * e))) > 250) { no("zona lejos de su objeto", int(s), int(k)); break; }
        }
      }
      if (fijas0.size() != fijas1.size()) { no("zonas del juego quitadas o repetidas", int(s), -1); continue; }
      for (std::size_t k = 0; k < fijas0.size(); ++k) {
        const auto &r0 = fijas0[k].first, &r1 = fijas1[k].first;
        if (std::memcmp(r0.data(), r1.data(), 0x44) != 0) { no("zona del juego cambiada", int(s), int(k)); continue; }
        const std::uint32_t q0 = objetoZona(r0), q1 = objetoZona(r1);
        if (tipoZona(r0) == 1) { if (std::memcmp(objeto(mapa.bin, q0) + 4, objeto(b, q1) + 4, 0x20) != 0 || clase(mapa.bin, q0) != clase(b, q1)) no("zona del juego en otro objeto", int(s), int(k)); }
        else if (tipoZona(r0) == 2) { if (fijas0[k].second + 0x44 + std::size_t(std::int32_t(q0)) - f0 != fijas1[k].second + 0x44 + std::size_t(std::int32_t(q1)) - f1) no("puntos de una zona de tipo 2", int(s), int(k)); }
        else if (q0 != q1) no("+0x44 cambiado", int(s), int(k));
      }

      const auto en0 = copiasEnDlf(mapa.dlf, plan, int(s)), en1 = copiasEnDlf(d, plan, int(s));
      auto lleva = [](const std::vector<std::uint8_t>& x, std::size_t p, const std::uint8_t* q, std::size_t tam) { return p + tam <= x.size() && std::memcmp(&x[p + 4], q + 4, tam - 4) == 0; };
      for (const auto p : en0) if (!lleva(mapa.dlf, p, &mapa.wld[a.ini], a.tam)) no("la sala del disco no esta donde dice DLF.RFF", int(s), -1);
      for (const auto p : en1) if (!lleva(d, p, &w[z.ini], z.tam)) no("la sala de DLF.RFF no es la de WLDEMD.HOG", int(s), -1);
      if (en0.size() != en1.size()) no("salas de menos en DLF.RFF", int(s), -1);

      if (rd32(mapa.bin, 0x10) == 0 && mapa.datModo != 3 && en1.empty()) no("sala que no esta en DLF.RFF", int(s), -1);
    }
    for (std::uint32_t i = 0; i < nobj; ++i) {
      const std::uint32_t c = clase(b, i);
      if (c != 0x47 && c != 0x48) continue;
      if (!zonasDe[i]) no("caja o arma sin zona", -1, int(i));
      else ++zonasObjeto;
    }
    for (std::uint32_t k = 0; k < total; ++k) if (!(b[0x30 + k / 8] >> (k % 8) & 1)) { no("mascara +0x30", -1, int(k)); break; }
    return mal == 0;
  }

  bool pruebaLlenar = true;
  bool pruebaCopia(const std::string& codigo) {
    int fallos = 0;
    auto ok = [&](bool c, const char* que) { logf("  %s  %s\n", c ? "BIEN" : "MAL ", que); if (!c) ++fallos; };
    logf("PRUEBA de la copia multijugador de %s en %s\n", codigo.c_str(), dirCopias.string().c_str());
    if (fs::exists(dirCopias / codigo)) { logf("  ya existe %s: la prueba necesita una carpeta vacia\n", (dirCopias / codigo).string().c_str()); return false; }
    ok(abrirCopia(codigo, true), "crear la copia");
    ok(fs::exists(dirCopias / codigo / "mapa.txt") && fs::exists(dirCopias / codigo / "salidas.txt"), "mapa.txt y salidas.txt escritos");
    const std::size_t nComprobadas = salidasComprobadas(codigo) ? salidasComprobadas(codigo)->size() : 0;
    ok(copia.salidas.size() == std::min<std::size_t>(12, nComprobadas), "12 salidas repartidas de las comprobadas (o todas si hay menos)");
    ok(mapa.contar(Categoria::CajaArmas) == 0 && mapa.contar(Categoria::ArmaSuelta) == 0, "sin las cajas ni las armas del juego");
    std::int32_t ini[3];
    std::memcpy(ini, mapa.objetos[std::size_t(mapa.jugador)].pos, sizeof ini);
    double ys = 0; int sala = -1;
    ok(sueloBajo(mapa, ini[0], ini[1], ini[2], ys, sala), "suelo bajo el inicio del jugador");
    auto punto = [&](double dx, double dz, double h[3], int& s) {
      double y = 0; s = -1;
      if (!sueloBajo(mapa, ini[0] + dx, ini[1] + 60, ini[2] + dz, y, s, 200)) { y = ys; s = sala; }
      h[0] = ini[0] + dx; h[1] = -y; h[2] = ini[2] + dz;
    };
    double h[3]; int s = -1;

    auto poner = [&](Herramienta que, double dx, double dz) {
      const std::size_t antes = mapa.objetos.size();
      for (int k = 0; k < 40 && mapa.objetos.size() == antes; ++k) { punto(dx + std::cos(k * 0.7) * 40 * k, dz + std::sin(k * 0.7) * 40 * k, h, s); anadir(que, h, s); }
      for (std::size_t k = 0; k < copia.salidas.size() && mapa.objetos.size() == antes; ++k) {
        double y = 0;
        const auto q = copia.salidas[k];
        if (!sueloBajo(mapa, q.p[0], q.p[1], q.p[2], y, s, 40)) continue;
        h[0] = q.p[0]; h[1] = -y; h[2] = q.p[2];
        anadir(que, h, s);
      }
      for (std::uint32_t k = 0; k < rd32(mapa.bin, 8) && mapa.objetos.size() == antes; ++k) {
        const std::size_t ob = rd32(mapa.bin, 0x20) + 76 * k;
        const std::uint32_t c = rd32(mapa.bin, rd32(mapa.bin, 0x1c) + 20 * rd32(mapa.bin, ob)) & 0xffff;
        double y = 0; std::int32_t q[3];
        std::memcpy(q, &mapa.bin[ob + 0x18], 12);
        if ((c != 0x47 && c != 0x48) || !sueloBajo(mapa, q[0], q[1], q[2], y, s, 80)) continue;
        h[0] = q[0]; h[1] = -y; h[2] = q[2];
        anadir(que, h, s);
      }
    };
    const std::size_t obj0 = mapa.objetos.size();
    punto(0, 0, h, s); anadir(Herramienta::Salida, h, s);
    contenidoCaja = 0x0f; poner(Herramienta::Caja, 150, 0);
    const int caja = sel.indice;
    contenidoArma = 0x08; poner(Herramienta::Arma, 0, 150);
    const int arma = sel.indice;
    poner(Herramienta::Chaleco, -150, 0);
    ok(copia.salidas.size() == std::min<std::size_t>(12, nComprobadas) + 1, "salida nueva");
    ok(mapa.objetos.size() == obj0 + 3 && mapa.contar(Categoria::CajaArmas) == 1 && mapa.contar(Categoria::ArmaSuelta) == 2, "caja, arma y chaleco nuevos");
    ok(mapa.objetos[std::size_t(caja)].palabras[9] == 0x0f && mapa.objetos[std::size_t(caja)].palabras[14] == 0x00020001u, "caja con su contenido y +0x38 de caja");
    ok(!mapa.objetos[std::size_t(caja)].salas.empty(), "caja en la lista de su sala");

    sel = {Seleccion::Objeto, caja};
    antesDeCambiar();
    punto(260, 90, h, s); moverSeleccionA(h, s);
    girarSeleccion(512);
    ok(anguloJuego(mapa.objetos[std::size_t(caja)].rumbo) == 512, "caja girada 45 grados");
    {
      const auto comoDisco = [&](const Objeto& o) {
        const auto& g = o.giro;
        return !cajaMalPuesta(o) && g[0] == 0 && g[3] == -4096 && g[4] == 0 && g[5] == 0 && g[6] == 0 && g[1] == g[8] && g[2] == -g[7] && std::abs(-o.caja[4] - o.pos[1]) <= 1 && std::abs(o.caja[4] - o.caja[1] - 43) <= 1;
      };
      Objeto x = mapa.objetos[std::size_t(caja)];
      ok(comoDisco(x), "caja de pie en el suelo, con el giro de las del juego");
      const std::int16_t liso[9] = {2896, 0, 2896, 0, 4096, 0, -2896, 0, 2896};
      std::memcpy(x.giro, liso, sizeof liso);
      Trozo tz;
      geometriaObjeto(mapa, x, tz);
      const bool mala = cajaMalPuesta(x) && anguloJuego(x.rumbo) == 512 && !comoDisco(x);
      ponerRumbo(x, anguloJuego(x.rumbo)); geometriaObjeto(mapa, x, tz);
      ok(mala && comoDisco(x) && anguloJuego(x.rumbo) == 512, "caja de una copia vieja: se endereza sin perder hacia donde mira");
      ok(!cajaMalPuesta(mapa.objetos[std::size_t(arma)]) && mapa.objetos[std::size_t(arma)].giro[4] == 4096, "arma suelta: giro liso, como las del juego");
    }

    {
      const auto salidas = copia.salidas;
      punto(0, 0, h, s); anadir(Herramienta::Salida, h, s, 1024);
      ok(copia.salidas.back().rumbo == 1024 && miraSel() == 1024, "salida puesta mirando a +x");
      const std::int32_t p[3] = {copia.salidas.back().p[0], copia.salidas.back().p[1] - kAlturaPie, copia.salidas.back().p[2]};
      double mejor = 0;
      for (int a = 0; a < 4096; a += 128) mejor = std::max(mejor, paredDelante(mapa, p, a));
      girarADespejado();
      ok(paredDelante(mapa, p, copia.salidas.back().rumbo) >= std::min(kParedCerca, mejor), "salida a lo despejado: no mira a la pared");
      deshacer();
      ok(copia.salidas.back().rumbo == 1024, "deshacer el giro de la salida");
      copia.salidas = salidas;
      sel = {Seleccion::Objeto, caja};
      const Objeto o0 = mapa.objetos[std::size_t(caja)];
      mirarHacia(300);
      const auto& o1 = mapa.objetos[std::size_t(caja)];
      ok(miraDe(o1) == 300 && anguloJuego(o1.rumbo) == 2348 && std::memcmp(o1.pos, o0.pos, sizeof o0.pos) == 0, "caja mirando a 300: su frente es el contrario a su rumbo");
      deshacer();
      ok(std::memcmp(mapa.objetos[std::size_t(caja)].giro, o0.giro, sizeof o0.giro) == 0, "deshacer el giro de la caja");
    }

    sel = {Seleccion::Objeto, arma};
    borrarSeleccion();
    ok(mapa.contar(Categoria::ArmaSuelta) == 1, "arma borrada");
    deshacer();
    ok(mapa.contar(Categoria::ArmaSuelta) == 2, "deshacer: el arma vuelve");
    rehacer();
    ok(mapa.contar(Categoria::ArmaSuelta) == 1, "rehacer: el arma se va otra vez");

    int especial = -1, municion = -1, suelta = -1;
    {
      const auto oc = contenidosOfrecidos(true, true), oa = contenidosOfrecidos(false, true);
      auto tiene = [](const std::vector<std::uint32_t>& l, std::uint32_t v) { return std::count(l.begin(), l.end(), v) > 0; };
      ok(oc.size() > 3 && oc[0] == 0x2012 && oc[1] == 0x2001 && oc[2] == 0x4000 && oa[0] == 0x2012 && !tiene(oa, 0x2001), "ESPECIAL arriba del todo, en cajas y sueltas; MUNICION, solo en cajas");
      bool ninguna = true;
      for (const std::uint32_t v : {12u, 15u, 28u}) ninguna &= !tiene(oc, v) && !tiene(oa, v);
      ok(ninguna && oc.size() == oa.size() + 1, "AU300, K3G4 y BALLESTA no se ofrecen");
      ok(nombreContenido(0x401f, true) == "GRANADA (con dato de chaleco)" && nombreContenido(0x4000, false) == "Chaleco" && nombreContenido(0x2012, true) != nombreContenido(0x12, true) && nombreContenido(0x2012, false) == nombreContenido(0x2012, true) &&
             nombreContenido(0x2001, true) == "MUNICIÓN" && nombreContenido(0x2001, false) == "Valor 0x2001" && nombreContenido(1, true) == "9 MM",
         "nombres de los contenidos");

      bool regla = true;
      for (std::uint32_t v = 0; v < 0x8000; ++v) {
        const bool bit = v & 0x2000, uno = (v & 0x3f) == 1;
        regla &= contenidoMunicion(v, true) == (bit && uno) && contenidoEspecial(v) == (bit && !uno) && !contenidoMunicion(v, false) && !(bit && contenidoRetirado(v, true));
      }
      ok(regla, "0x2001 es municion; los demas con 0x2000, especiales");
      ok(cajasQueDaranMunicion() == 1, "sin cajas especiales ni de municion: la de arma dara municion");
      contenidoArma = kEspecial; poner(Herramienta::Arma, 0, 150);
      suelta = sel.indice;
      {
        auto s0 = [&]() -> const Objeto& { return mapa.objetos[std::size_t(suelta)]; };
        ok(mapa.contar(Categoria::ArmaSuelta) == 2 && s0().claseId == 0x47 && s0().palabras[9] == 0x2012 && esEspecial(s0()) && colorObjeto(s0()) == colorEspecial() && !contenidoRetirado(s0().palabras[9], false),
           "especial SUELTA puesta, con su color");
        ok(cajasQueDaranMunicion() == 1, "una especial suelta no cambia lo que dan las cajas");
        cambiarContenido(suelta, 8); ok(!esEspecial(s0()) && colorObjeto(s0()) != colorEspecial(), "cambiarla por un arma normal");
        deshacer(); ok(esEspecial(s0()), "deshacer: suelta y especial otra vez");
      }
      contenidoCaja = kEspecial; poner(Herramienta::Caja, 0, -150);
      especial = sel.indice;
      auto dentro = [&] { return mapa.objetos[std::size_t(especial)].palabras[9]; };
      ok(mapa.contar(Categoria::CajaArmas) == 2 && dentro() == 0x2012 && esEspecial(mapa.objetos[std::size_t(especial)]) && colorObjeto(mapa.objetos[std::size_t(especial)]) != colorCategoria(Categoria::CajaArmas), "caja especial puesta, con su color");
      cambiarContenido(especial, 4);
      ok(dentro() == 4 && !esEspecial(mapa.objetos[std::size_t(especial)]) && cajasQueDaranMunicion() == 2, "cambiarla por una normal");
      deshacer(); ok(dentro() == 0x2012 && cajasQueDaranMunicion() == 0, "deshacer: especial otra vez, y cada caja da lo suyo");
      rehacer(); ok(dentro() == 4, "rehacer: normal");
      deshacer();
      deshacer(); ok(mapa.contar(Categoria::CajaArmas) == 1, "deshacer: sin la caja especial");
      rehacer(); ok(mapa.contar(Categoria::CajaArmas) == 2 && dentro() == 0x2012, "rehacer: vuelve la caja especial");
      cambiarContenido(especial, kCajaMunicion);
      {
        const auto& o = mapa.objetos[std::size_t(especial)];
        ok(dentro() == 0x2001 && esMunicion(o) && !esEspecial(o) && colorObjeto(o) != colorEspecial() && colorObjeto(o) != colorCategoria(Categoria::CajaArmas) && cajasQueDaranMunicion() == 0,
           "cambiarla por una de municion, con su color");
      }
      deshacer(); ok(dentro() == 0x2012, "deshacer: especial otra vez");
      contenidoCaja = kCajaMunicion; poner(Herramienta::Caja, 150, -150);
      municion = sel.indice;
      ok(mapa.contar(Categoria::CajaArmas) == 3 && municion != especial && esMunicion(mapa.objetos[std::size_t(municion)]) && dentro() == 0x2012, "caja de municion nueva, al lado de la especial");
    }

    ok(guardarCopia(), "guardar");
    ok(aviso.find("ya no se usan") != std::string::npos, "al guardar avisa del arma retirada");
    struct Q { int cat; std::int32_t p[3]; std::uint32_t w24; int rumbo; };
    std::vector<Q> esperado;
    for (const auto& o : mapa.objetos)
      if (o.cat == Categoria::CajaArmas || o.cat == Categoria::ArmaSuelta) esperado.push_back({int(o.cat), {o.pos[0], o.pos[1], o.pos[2]}, o.palabras[9], anguloJuego(o.rumbo)});
    const auto salidas = copia.salidas;
    const std::size_t nobj = mapa.objetos.size();
    std::vector<std::uint8_t> guardado;
    { std::ifstream fb(copia.carpeta / (codigo + ".BIN"), std::ios::binary); guardado.assign(std::istreambuf_iterator<char>(fb), std::istreambuf_iterator<char>()); }
    std::string motivo;
    ok(binReescribible(guardado, motivo), "el .BIN guardado tiene la forma de los del juego");
    ok(guardado.size() % 2048 == 0, "el .BIN guardado ocupa sectores enteros");
    {
      const std::size_t ob = rd32(guardado, 0x20) + 76 * std::size_t(especial);
      ok(rd32(guardado, ob + 0x24) == 0x2012 && (rd32(guardado, rd32(guardado, 0x1c) + 20 * rd32(guardado, ob)) & 0xffff) == 0x48, "la caja especial en el .BIN: clase 0x48, +0x24 = 0x2012");
      const std::size_t om = rd32(guardado, 0x20) + 76 * std::size_t(municion);
      ok(rd32(guardado, om + 0x24) == 0x2001 && (rd32(guardado, rd32(guardado, 0x1c) + 20 * rd32(guardado, om)) & 0xffff) == 0x48, "la caja de municion en el .BIN: clase 0x48, +0x24 = 0x2001");
    }
    {
      std::vector<std::uint8_t> dg;
      { std::ifstream f(copia.carpeta / "DLF.RFF", std::ios::binary); dg.assign(std::istreambuf_iterator<char>(f), {}); }
      std::string md;
      ok(dlfCoherente(dg, md), "DLF.RFF guardado con la cabecera coherente");
      if (dg.size() > 0x70) {
        const std::uint32_t w0 = rd32(dg, 0), w3 = rd32(dg, 0xc), o0 = rd32(mapa.dlf, 0), of = rd32(mapa.dlf, 0x2c);
        const std::size_t util = finUtilBin(guardado);
        ok(w0 - w3 == util && std::equal(guardado.begin(), guardado.begin() + std::ptrdiff_t(util), dg.begin() + w3), "DLF.RFF lleva el .BIN guardado en +0xc");
        ok(dg.size() >= w0 + (of - o0) && std::equal(mapa.dlf.begin() + o0, mapa.dlf.begin() + rd32(mapa.dlf, 8), dg.begin() + w0) && rd32(dg, 0x2c) - w0 == of - o0, "DLF.RFF: modelos iguales que en el disco, corridos");
        ok(dg.size() % 2048 == 0, "DLF.RFF ocupa sectores enteros");
        try { auto h = HogArchive::parse(editor::copia(std::as_bytes(std::span<const std::uint8_t>(dg)).subspan(w0, rd32(dg, 4) - w0))); ok(h.entries().size() > 0, "los modelos de DLF.RFF se leen"); }
        catch (const std::exception&) { ok(false, "los modelos de DLF.RFF se leen"); }
      }
    }
    try { auto mo = MissionObjects::parse(std::as_bytes(std::span(guardado))); ok(mo.objects().size() == nobj, "el .BIN guardado se lee con el lector de la biblioteca"); }
    catch (const std::exception&) { ok(false, "el .BIN guardado se lee con el lector de la biblioteca"); }
    int nz = 0;
    ok(comprobarZonas(nz) && nz == int(esperado.size()), "zonas de contacto: una por caja y arma, las del juego intactas");

    cerrarCopia();
    ok(abrirCopia(codigo, false), "volver a abrir la copia");
    ok(aviso.find("ya no se usan") != std::string::npos && mapa.objetos[std::size_t(caja)].palabras[9] == 0x0f, "al abrir avisa del arma retirada, y la conserva");
    ok(esEspecial(mapa.objetos[std::size_t(especial)]) && mapa.objetos[std::size_t(especial)].palabras[9] == 0x2012, "volver a abrir: la caja especial sigue siendo especial");
    ok(esEspecial(mapa.objetos[std::size_t(suelta)]) && mapa.objetos[std::size_t(suelta)].claseId == 0x47 && mapa.objetos[std::size_t(suelta)].palabras[9] == 0x2012, "volver a abrir: la especial suelta, tambien");
    ok(esMunicion(mapa.objetos[std::size_t(municion)]) && mapa.objetos[std::size_t(municion)].palabras[9] == 0x2001, "volver a abrir: la de municion sigue siendo de municion");
    ok(copia.salidas.size() == salidas.size(), "mismas salidas");
    bool igual = copia.salidas.size() == salidas.size();
    for (std::size_t i = 0; igual && i < salidas.size(); ++i) igual = std::memcmp(copia.salidas[i].p, salidas[i].p, 12) == 0 && copia.salidas[i].rumbo == salidas[i].rumbo;
    ok(igual, "salidas iguales (posicion y rumbo)");
    std::vector<Q> leido;
    for (const auto& o : mapa.objetos)
      if (o.cat == Categoria::CajaArmas || o.cat == Categoria::ArmaSuelta) leido.push_back({int(o.cat), {o.pos[0], o.pos[1], o.pos[2]}, o.palabras[9], anguloJuego(o.rumbo)});
    igual = leido.size() == esperado.size();
    for (std::size_t i = 0; igual && i < leido.size(); ++i)
      igual = leido[i].cat == esperado[i].cat && std::memcmp(leido[i].p, esperado[i].p, 12) == 0 && leido[i].w24 == esperado[i].w24 && leido[i].rumbo == esperado[i].rumbo;
    ok(igual, "cajas y armas iguales (posicion, contenido, rumbo)");

    {
      Mapa m0;
      std::string e0;
      if (cargarMapa(*disco, mapa.ruta, m0, e0)) {
        auto clave = [](const Objeto& o) { std::string k(reinterpret_cast<const char*>(o.palabras), 0x30); k += char(o.claseId); return k; };
        std::multimap<std::string, std::size_t> enDisco;
        for (std::size_t i = 0; i < m0.objetos.size(); ++i) enDisco.emplace(clave(m0.objetos[i]), i);
        int revisados = 0, malos = 0, aMenos1 = 0, luces = 0;
        for (const auto& o : mapa.objetos) {
          auto it = enDisco.find(clave(o));
          if (it == enDisco.end()) continue;

          for (auto [a, b] = enDisco.equal_range(it->first); a != b; ++a) if (m0.objetos[a->second].palabras[12] == o.palabras[12]) { it = a; break; }
          const auto& o0 = m0.objetos[it->second];
          const std::uint32_t l0 = o0.palabras[12], l = o.palabras[12];
          if (l0 == 0xffffffffu) { if (l != l0) ++malos; continue; }
          ++revisados;
          bool bien;
          if (!esEnlace(o0)) { bien = l == l0; ++luces; }
          else if (l0 >= m0.objetos.size()) bien = false;
          else {
            const auto& d0 = m0.objetos[l0];
            const bool quitado = d0.cat == Categoria::CajaArmas || d0.cat == Categoria::ArmaSuelta;
            if (quitado) { bien = l == 0xffffffffu; ++aMenos1; }
            else bien = l < mapa.objetos.size() && clave(mapa.objetos[l]) == clave(d0);
          }
          if (!bien) { ++malos; logf("  enlace mal: obj %d (clase %02x) +0x30 %d, en el disco %d\n", o.indice, o.claseId, int(l), int(l0)); }
        }
        logf("  enlaces revisados %d (a -1 por caja quitada %d, numeros de luz sin tocar %d), mal %d\n", revisados, aMenos1, luces, malos);
        ok(malos == 0, "enlaces +0x30 al mismo objeto que en el disco y numeros de luz iguales");
      } else ok(false, "cargar el mapa del disco para comparar enlaces");
    }

    {

      {
        const Estado antes = estadoActual();
        std::int32_t p0[3];
        std::memcpy(p0, mapa.objetos[std::size_t(mapa.jugador)].pos, sizeof p0);
        int si = -1, sb = -1;
        ok(haySuelo(p0, si) && std::all_of(mapa.objetos.begin(), mapa.objetos.end(), [&](const Objeto& o) { return o.cat != Categoria::Salida || haySuelo(o.pos, sb); }), "los inicios del disco tienen suelo");
        estadoCaras(expandir(mapa, mapa.primeraCara[std::size_t(si)], Alcance::Sala), EstadoCara::Quitada);
        const bool alguna = std::any_of(copia.salidas.begin(), copia.salidas.end(), [&](const Salida& q) { return haySuelo(q.p, sb); });
        const std::string que = arreglarSinSuelo();
        const auto& j = mapa.objetos[std::size_t(mapa.jugador)];
        logf("  sala del inicio (%d) quitada: %s\n", si, que.c_str());
        ok(!que.empty() && haySuelo(j.pos, sb) == alguna, alguna ? "inicio sin suelo: llevado a una salida con suelo" : "inicio sin suelo y sin salidas buenas: avisa");
        ponerEstado(antes);
        ok(std::memcmp(p0, mapa.objetos[std::size_t(mapa.jugador)].pos, sizeof p0) == 0 && mapa.geo == antes.geo, "y vuelve a su sitio");
      }

      {
        const auto pz = planificarZonas(mapa);
        int justa = -1;
        for (int q = 0; q < int(pz.salas.size()); ++q)
          if (pz.vale(q) && mapa.salas[std::size_t(q)].poligonos >= 60 && mapa.salas[std::size_t(q)].secciones < kMaxSecciones - 3 && (justa < 0 || pz.hueco(q) < pz.hueco(justa))) justa = q;
        if (justa >= 0) {
          const int otra = justa ? 0 : int(pz.salas.size()) - 1;
          const std::ptrdiff_t h0 = pz.hueco(justa), o0 = otra != justa && pz.vale(otra) ? pz.hueco(otra) : 0;
          const Estado antes = estadoActual();
          std::vector<std::int32_t> suelo, resto;
          for (std::int32_t c = mapa.primeraCara[std::size_t(justa)]; c < mapa.primeraCara[std::size_t(justa) + 1]; ++c) {
            double nn[3];
            normalCara(mapa.caras[std::size_t(c)], nn);
            (std::fabs(nn[1]) > 0.7 ? suelo : resto).push_back(c);
          }
          std::ptrdiff_t h = h0;
          bool sube = true;
          for (std::size_t k = 0; k < resto.size(); k += std::max<std::size_t>(1, resto.size() / 4)) {
            estadoCaras({resto.begin() + std::ptrdiff_t(k), resto.begin() + std::ptrdiff_t(std::min(resto.size(), k + std::max<std::size_t>(1, resto.size() / 4)))}, EstadoCara::Quitada);
            const auto h1 = planificarZonas(mapa).hueco(justa);
            sube = sube && h1 >= h;
            h = h1;
          }
          const std::ptrdiff_t o1 = otra != justa && pz.vale(otra) ? planificarZonas(mapa).hueco(otra) : 0;
          int muros = 0;
          for (int k = 0; k < 24; ++k) {
            const auto& c = mapa.caras[std::size_t(suelo.empty() ? mapa.primeraCara[std::size_t(justa)] : suelo[std::size_t(k) % suelo.size()])];
            Muro w;
            const int x = (c.v[0][0] + c.v[1][0] + c.v[2][0]) / 3, y = -(c.v[0][1] + c.v[1][1] + c.v[2][1]) / 3, z = (c.v[0][2] + c.v[1][2] + c.v[2][2]) / 3;
            w.a[0] = x - 60 - k; w.b[0] = x + 60 + k; w.a[1] = w.b[1] = y; w.a[2] = z - 20; w.b[2] = z + 20 + k; w.alto = 300;
            if (colocarMuro(-1, w)) ++muros;
          }
          int nzz = 0;
          const bool bien = guardarCopia() && comprobarZonas(nzz);
          logf("  sala mas justa (%d, %d caras): quedaban %td bytes; quitando %zu caras, %td; luego, %d muros y quedan %td; la sala %d sigue con %td\n", justa, mapa.salas[std::size_t(justa)].poligonos, h0, resto.size(), h, muros,
               planificarZonas(mapa).hueco(justa), otra, o1);

          ok(sube && (resto.empty() || h > h0 || h0 >= std::ptrdiff_t(pz.bloque)) && o1 == o0, "quitar trozos de una sala deja sitio en ella y no en otra");
          ok(bien, "guardar la sala con trozos quitados y muros en su sitio");
          ponerEstado(antes);
        }
      }

      int cambiadas = 0, solidas = 0;
      std::set<std::int32_t> vistas;
      const EstadoCara es[3] = {EstadoCara::Atravesable, EstadoCara::Invisible, EstadoCara::Quitada};
      for (const auto modo : {Alcance::Pieza, Alcance::Superficie}) {
        vistas.clear();
        for (std::int32_t c = 0; c < std::int32_t(mapa.caras.size()) && cambiadas < 6; ++c) {
          const auto& q = mapa.caras[std::size_t(c)];
          if (vistas.count(c) || !q.seVe || !q.choca || mapa.estado(q) != EstadoCara::Normal) continue;
          const auto g = expandir(mapa, c, modo);
          vistas.insert(g.begin(), g.end());
          if (g.size() < 4 || g.size() > 40) continue;
          carasSel = {g.begin(), g.end()};
          estadoElegidas(es[cambiadas++ % 3]);
        }
      }
      for (std::int32_t c = 0; c < std::int32_t(mapa.caras.size()) && solidas < 3; ++c) {
        const auto& q = mapa.caras[std::size_t(c)];
        if (q.seVe && !q.choca && mapa.estado(q) == EstadoCara::Normal) { estadoCaras(expandir(mapa, c, Alcance::Cara), EstadoCara::Solida); solidas += mapa.estado(q) == EstadoCara::Solida; }
      }
      const auto cruzables = std::count_if(mapa.caras.begin(), mapa.caras.end(), [](const Cara& q) { return q.seVe && !q.choca; });
      ok(cambiadas >= 3 && (solidas > 0) == (cruzables > 0), "piezas atravesables, invisibles, quitadas y solidas");
      int chica = -1;
      for (const auto& q : mapa.salas) if (q.poligonos > 0 && q.indice != sala && (chica < 0 || q.poligonos < mapa.salas[std::size_t(chica)].poligonos)) chica = q.indice;
      if (chica >= 0) {
        const auto g = expandir(mapa, mapa.primeraCara[std::size_t(chica)], Alcance::Sala);
        const Geo antes = mapa.geo;
        const std::size_t tris = mapa.opaco.size() + mapa.semi.size();
        estadoCaras(g, EstadoCara::Quitada);
        ok(mapa.salas[std::size_t(chica)].opaco.cuantos + mapa.salas[std::size_t(chica)].semi.cuantos == 0 && int(g.size()) == mapa.salas[std::size_t(chica)].poligonos, "sala entera quitada: no se dibuja nada");
        const Geo con = mapa.geo;
        deshacer();
        ok(mapa.geo == antes && mapa.opaco.size() + mapa.semi.size() == tris, "deshacer: la sala vuelve");
        rehacer();
        ok(mapa.geo == con, "rehacer: la sala se va otra vez");
      }

      std::vector<int> deco;
      const std::size_t nObj = mapa.objetos.size();
      for (const auto& o : mapa.objetos) if (esDecorado(o) && objetoEditable(o)) deco.push_back(o.indice);
      logf("  objetos del mapa que se pueden quitar o mover: %zu\n", deco.size());
      if (!deco.empty()) {
        const auto q = std::size_t(deco[0]);
        const auto salasQ = mapa.objetos[q].salas;
        const std::size_t tr = mapa.triSel.size();
        sel = {Seleccion::Objeto, deco[0]};
        borrarSeleccion();
        ok(mapa.objetos.size() == nObj && mapa.objetos[q].quitado && mapa.objetos[q].salas.empty() && mapa.triSel.size() <= tr, "quitar un objeto del mapa no renumera nada");
        quitarDecorado(deco[0], false);
        ok(!mapa.objetos[q].quitado && mapa.objetos[q].salas == salasQ && mapa.triSel.size() == tr, "volver a ponerlo");
        deshacer();
        ok(mapa.objetos[q].quitado && mapa.objetos[q].salas.empty(), "deshacer: quitado otra vez");
      }
      if (deco.size() > 1) {
        const auto q = std::size_t(deco.back());
        sel = {Seleccion::Objeto, deco.back()};
        const Objeto a = mapa.objetos[q];
        antesDeCambiar();
        const std::int32_t p[3] = {a.pos[0] + 40, a.pos[1], a.pos[2] - 30};
        posicionSeleccion(p);
        for (int k = 0; k < 8; ++k) girarSeleccion(512);
        bool igual = std::memcmp(mapa.objetos[q].pos, p, sizeof p) == 0 && !mapa.objetos[q].salas.empty();
        for (int k = 0; k < 9; ++k) igual &= std::abs(mapa.objetos[q].giro[k] - a.giro[k]) <= 8;
        ok(igual, "mover y dar la vuelta entera a un objeto del mapa");
        girarSeleccion(512);
      }
      const auto objs = mapa.objetos;

      int paredes = 0, cajas = 0;
      const auto donde = copia.salidas;
      for (const auto& q : donde) {
        const double p[3] = {double(q.p[0]) - 170, -double(q.p[1] - kAlturaPie), double(q.p[2]) - 110}, r[3] = {double(q.p[0]) + 230, p[1], double(q.p[2]) + 160};
        if (paredes < 2) paredes += anadirMuro(p, r, false);
        else if (cajas < 2) { altoMuro = 180; cajas += anadirMuro(p, r, true); altoMuro = 400; }
      }
      logf("  muros puestos: %d paredes, %d cajas; caras cambiadas %zu\n", paredes, cajas, mapa.geo.caras.size());
      ok(planificarZonas(mapa).faltan == 0 && int(mapa.geo.muros.size()) == paredes + cajas, "muros: solo los que caben");
      if (paredes + cajas > 0) {

        {
          const auto claro = mapa.opaco;
          auto suma = [](const std::vector<Vert>& v) { double t = 0; for (const auto& x : v) t += x.r + x.g + x.b; return t; };
          const auto t0 = std::chrono::steady_clock::now();
          antesDeCambiar();
          bool puesto = true;
          for (const int i : {0, int(mapa.geo.muros.size()) - 1}) { auto w = mapa.geo.muros[std::size_t(i)]; w.negro = true; w.fundido = 600; puesto &= colocarMuro(i, w); }
          const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
          logf("  muros negros: luz %.0f -> %.0f, vertices %zu -> %zu, %.0f ms\n", suma(claro), suma(mapa.opaco), claro.size(), mapa.opaco.size(), ms);
          ok(puesto && mapa.opaco.size() > claro.size() && suma(mapa.opaco) < suma(claro), "pintar de negro un muro y una caja");
          deshacer();
          ok(mapa.opaco.size() == claro.size() && std::memcmp(mapa.opaco.data(), claro.data(), claro.size() * sizeof(Vert)) == 0, "deshacer: la luz vuelve a ser la de antes");
          rehacer();
        }

        {
          Muro w = mapa.geo.muros[0], q = w;
          q.choca = false;
          ok(w.negro && w.choca && sitioMuros({q}, q.sala).bytes == 44 + 2 * 16 + 4 * 8, "un muro negro sin choque: dos caras");
          antesDeCambiar();
          int enteros = 0, ligeros = 0;
          for (int k = 0; k < 60 && ligeros < 2; ++k) {
            Muro n = w;
            for (auto* p : {n.a, n.b}) { p[0] += 3 * (k + 1); }
            if (!colocarMuro(-1, n)) break;
            (mapa.geo.muros.back().choca ? enteros : ligeros)++;
          }
          logf("  muros negros hasta llenar la sala %d: %d enteros y %d que solo tapan; quedan %td bytes\n", w.sala, enteros, ligeros, planificarZonas(mapa).hueco(w.sala));
          ok(planificarZonas(mapa).faltan == 0, "llenar la sala de muros negros");
          int nzz = 0;
          ok(guardarCopia() && comprobarZonas(nzz), "guardar la sala llena de muros negros");
          deshacer();
        }

        {
          antesDeCambiar();
          if (mapa.geo.muros.size() > 2) mapa.geo.muros.erase(mapa.geo.muros.begin() + 1, mapa.geo.muros.end() - 1);
          const int ultimo = int(mapa.geo.muros.size()) - 1;
          std::vector<Muro> buenos;
          int probados = 0, puestos = 0, guardados = 0, cruzan = 0;
          const auto& v = imagenes(mapa);
          const std::size_t paso = std::max<std::size_t>(1, v.size() / 24);
          for (std::size_t k = 0; k < v.size(); k += paso) {
            const int i = k / paso % 3 == 2 ? ultimo : 0;
            Muro w = mapa.geo.muros[std::size_t(i)];
            w.negro = false; w.fundido = Muro{}.fundido; w.textura = true; w.choca = k / paso % 5 != 4; w.piel = pielDe(v[k]); w.piel.luz = 60 + int(k % 5) * 25;
            for (std::size_t g = 0; g < k / paso % 4; ++g) w.piel.orient = orientar(w.piel.orient, true);
            if (k / paso % 7 > 3) w.piel.orient = orientar(w.piel.orient, false);
            ajustarVeces(w);
            ++probados;
            const auto antes = mapa.geo;
            antesDeCambiar();

            if (!colocarMuro(i, w)) {
              pilaDeshacer.pop_back();
              if (!(mapa.geo == antes)) ok(false, "un muro con textura que no cabe se queda como estaba");
              continue;
            }
            ++puestos; cruzan += !w.choca;
            {
              const auto& tz = mapa.trozosSalas[std::size_t(mapa.geo.muros[std::size_t(i)].sala)];
              bool sale = false;
              for (std::size_t c = 0; c < tz.caraOp.size(); ++c) sale = sale || (tz.caraOp[c] < 0 && (tz.op[3 * c].tpage & 31) == v[k].pag);
              if (!sale) ok(false, "el muro con textura se dibuja");
            }
            int nzz = 0;
            if (guardarCopia() && comprobarZonas(nzz)) ++guardados;
            else ok(false, "guardar un muro con textura");
            buenos.push_back(mapa.geo.muros[std::size_t(i)]);
            deshacer();
          }
          logf("  muros con textura: %zu dibujos en el mapa; %d probados, %d puestos (%d se cruzan) y %d releidos bien\n", v.size(), probados, puestos, cruzan, guardados);
          ok(!v.empty() && puestos == guardados && puestos > 0, "muros con textura: cada punto con su dibujo, por los dos lados");

          const bool deLaCaja = !buenos.empty() && buenos[0].caja != mapa.geo.muros[0].caja;
          deshacer();
          if (!buenos.empty()) { antesDeCambiar(); if (!colocarMuro(deLaCaja ? int(mapa.geo.muros.size()) - 1 : 0, buenos[0])) pilaDeshacer.pop_back(); }
        }
        sel = {Seleccion::Muro, 0};
        const auto w0 = mapa.geo.muros[0];
        antesDeCambiar();
        const double h2[3] = {(w0.a[0] + w0.b[0]) / 2.0 + 30, -double(w0.a[1]), (w0.a[2] + w0.b[2]) / 2.0 + 30};
        aviso.clear();
        moverSeleccionA(h2, -1);
        const auto w1 = mapa.geo.muros[0];
        if (w1 == w0) {
          logf("  el muro no se pudo mover: %s\n", aviso.c_str());
          ok(aviso.rfind("No cabe: el muro ocupa", 0) == 0, "un muro que no cabe al moverlo se queda como estaba");
        } else ok(w1.b[0] - w1.a[0] == w0.b[0] - w0.a[0] && w1.b[2] - w1.a[2] == w0.b[2] - w0.a[2] && std::abs(w1.a[0] - w0.a[0] - 30) <= 1, "mover un muro no lo deforma");

        int giradas = 0;
        for (int i = 0; i < int(mapa.geo.muros.size()); ++i) {
          sel = {Seleccion::Muro, i};
          const auto v0 = mapa.geo.muros[std::size_t(i)];
          mirarHacia(miraSel() + 300);
          const auto v1 = mapa.geo.muros[std::size_t(i)];
          if (v1 == v0) continue;
          ++giradas;
          const double l0 = std::hypot(double(v0.b[0] - v0.a[0]), double(v0.b[2] - v0.a[2])), l1 = std::hypot(double(v1.b[0] - v1.a[0]), double(v1.b[2] - v1.a[2]));
          ok(std::fabs(l0 - l1) < 2 && std::abs(v0.a[0] + v0.b[0] - v1.a[0] - v1.b[0]) <= 2 && (!v0.caja || (v1.giro == 300 && v1.a[0] == v0.a[0])), v0.caja ? "girar una caja invisible" : "girar un muro");
        }
        logf("  muros girados: %d de %zu\n", giradas, mapa.geo.muros.size());

        const double e0[3] = {100, 0, 50}, e1[3] = {500, 0, 250};
        double lejos[2] = {1e9, 1e9};
        for (const auto& c : carasMuro(muroEntre(e0, e1, true, 200, 400))) for (const auto& v : c.v) { lejos[0] = std::min(lejos[0], std::hypot(v[0] - e0[0], v[2] - e0[2])); lejos[1] = std::min(lejos[1], std::hypot(v[0] - e1[0], v[2] - e1[2])); }
        ok(lejos[0] < 2.5 && lejos[1] < 2.5, "caja girada: pasa por las dos esquinas pinchadas");
      }
      const Geo geo = mapa.geo;
      ok(guardarCopia() && fs::exists(copia.carpeta / "geometria.txt"), "guardar con piezas y muros");
      ok(comprobarZonas(nz), "salas guardadas: caras, muros, luces y zonas como toca");
      cerrarCopia();
      ok(mapa.geo.vacia(), "el mapa del disco se abre sin cambios");
      ok(abrirCopia(codigo, false) && mapa.geo == geo, "volver a abrir: mismas piezas y mismos muros");
      {
        bool bien = mapa.objetos.size() == objs.size();
        for (std::size_t i = 0; bien && i < objs.size(); ++i) {
          if (!esDecorado(objs[i])) continue;
          const auto &x = mapa.objetos[i], &y = objs[i];
          bien = x.quitado == y.quitado && x.salas == y.salas && std::memcmp(x.palabras, y.palabras, sizeof x.palabras) == 0;
        }
        ok(bien, "volver a abrir: mismos objetos quitados, movidos y girados");

        for (const int i : deco) decoradoDelDisco(i);
        bien = true;
        for (const int i : deco) { const auto* d = delDisco(i); const auto& x = mapa.objetos[std::size_t(i)]; bien &= d && !x.quitado && x.salas == d->salas && std::memcmp(x.pos, d->pos, 12) == 0 && std::memcmp(x.giro, d->giro, 18) == 0; }
        ok(bien, "como en el juego: cada objeto vuelve a su sitio, giro y salas");
        while (!pilaDeshacer.empty()) deshacer();
      }
      std::vector<std::uint8_t> wg;
      { std::ifstream f(copia.carpeta / "WLDEMD.HOG", std::ios::binary); wg.assign(std::istreambuf_iterator<char>(f), {}); }
      ok(escribirWld(mapa, planificarZonas(mapa)) == wg, "volver a guardar da el mismo WLDEMD.HOG");
      try { auto wh = HogArchive::parse(editor::copia(std::as_bytes(std::span<const std::uint8_t>(wg)))); for (const auto& e : wh.entries()) (void)EmdScene::parse(wh.file(e.name)); ok(true, "el lector de la biblioteca lee todas las salas"); }
      catch (const std::exception& ex) { logf("  %s\n", ex.what()); ok(false, "el lector de la biblioteca lee todas las salas"); }
    }

    if (pruebaLlenar) {
      int puestas = 0, seguidas = 0;
      for (int k = 0; k < 400 && seguidas < 150; ++k) {
        const std::size_t antes = mapa.objetos.size();
        punto(std::cos(k * 0.7) * (150 + 25 * k), std::sin(k * 0.7) * (150 + 25 * k), h, s);
        anadir(k % 3 ? Herramienta::Caja : Herramienta::Chaleco, h, s);
        if (mapa.objetos.size() > antes) { ++puestas; seguidas = 0; } else ++seguidas;
      }
      for (std::size_t antes = 0; antes != mapa.objetos.size();) { antes = mapa.objetos.size(); poner(Herramienta::Caja, 0, 0); puestas += int(mapa.objetos.size() - antes); }
      const auto t0 = std::chrono::steady_clock::now();
      std::string e1;
      const auto bb = escribirBin(mapa, e1); const auto dd = escribirDlfCopia(mapa, bb, e1);
      logf("  escribir BIN y DLF: %.2f ms", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
      const auto t1 = std::chrono::steady_clock::now();
      const auto pz = planificarZonas(mapa);
      logf("; plan de zonas: %.2f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count());
      logf("  lleno: %d objetos mas; zonas %u de %u; %s\n", puestas, pz.usadas, pz.tope, aviso.c_str());
      ok(guardarCopia(), "guardar el mapa lleno");
      ok(comprobarZonas(nz) && nz == mapa.contar(Categoria::CajaArmas) + mapa.contar(Categoria::ArmaSuelta), "mapa lleno: todas con su zona");
    }

    {
      std::string e3;
      const auto bin0 = escribirBin(mapa, e3);
      const auto sal0 = copia.salidas;
      const Geo geo0 = mapa.geo;
      const int nc = mapa.contar(Categoria::CajaArmas), na = mapa.contar(Categoria::ArmaSuelta);
      ok(nc > 0 && na > 0 && !sal0.empty() && limpiar(false, true, false) == nc && mapa.contar(Categoria::CajaArmas) == 0 && mapa.contar(Categoria::ArmaSuelta) == na && copia.salidas.size() == sal0.size(),
         "limpiar solo las cajas");
      deshacer();
      ok(limpiar(true, true, true) == nc + na + int(sal0.size()) && copia.salidas.empty() && mapa.objetos.size() == disco_.size() && mapa.contar(Categoria::CajaArmas) + mapa.contar(Categoria::ArmaSuelta) == 0 &&
             mapa.geo == geo0, "limpiar todo: solo quedan los objetos del mapa, con sus piezas y muros");
      bool resto = true;
      for (std::size_t i = 0; i < disco_.size() && resto; ++i) resto = mapa.objetos[i].claseId == disco_[i].claseId && mapa.objetos[i].modelo == disco_[i].modelo;
      ok(resto && limpiar(true, true, true) == 0, "limpiar otra vez no hace nada");
      {

        const auto binAntes = escribirBin(mapa, e3);
        const bool antes = capas.delJuego;
        int mal = 0, flechas = 0;
        capas.delJuego = false;
        for (const auto& o : mapa.objetos) {
          mal += objetoVisible(o) != (esDecorado(o) || (o.cat == Categoria::Puerta && o.modelo.empty()) || (mapa.tipo == TipoMapa::DosJugadores && o.cat == Categoria::Objeto));
          flechas += o.claseId == 0x0a && fueraMultijugador(mapa, o);
        }
        capas.delJuego = true;
        for (const auto& o : mapa.objetos) mal += !objetoVisible(o);
        capas.delJuego = antes;
        ok(mal == 0 && cuantosFuera() > 0 && (mapa.tipo != TipoMapa::Minijuego || flechas == 56) && escribirBin(mapa, e3) == binAntes,
           ("mapa limpio: se ve el decorado y no lo que no sale en el multijugador (" + std::to_string(cuantosFuera()) + ")").c_str());
      }
      deshacer();
      bool igual = copia.salidas.size() == sal0.size();
      for (std::size_t i = 0; igual && i < sal0.size(); ++i) igual = std::memcmp(copia.salidas[i].p, sal0[i].p, 12) == 0 && copia.salidas[i].rumbo == sal0[i].rumbo;
      ok(igual && escribirBin(mapa, e3) == bin0, "deshacer una vez: vuelve todo");
      if (pruebaLlenar) {
        limpiar(true, true, true);
        ok(guardarCopia() && aviso.find("automáticas") != std::string::npos, "guardar el mapa limpio avisa de que no hay salidas");
        ok(comprobarZonas(nz) && nz == 0, "mapa limpio: sin zonas de cajas ni armas, las del juego intactas");
        cerrarCopia();
        ok(abrirCopia(codigo, false) && copia.salidas.empty() && mapa.objetos.size() == disco_.size() && mapa.geo == geo0, "volver a abrir el mapa limpio");
      }
    }

    mapa.geo = {};
    rehacerSalas(mapa);
    recuperarOriginales();
    std::string e2;
    ok(escribirBin(mapa, e2) == mapa.bin, "volver a las cajas del juego reproduce el .BIN del disco byte a byte");
    ok(escribirDlfCopia(mapa, escribirBin(mapa, e2), e2) == mapa.dlf, "y el DLF.RFF del disco byte a byte");
    ok(escribirWld(mapa, planificarZonas(mapa)) == mapa.wld, "y el WLDEMD.HOG del disco byte a byte");
    if (pruebaLlenar) ok(guardarCopia() && !fs::exists(copia.carpeta / "geometria.txt"), "sin cambios no queda geometria.txt");
    copia.cambios = false;
    logf("PRUEBA %s: %s (%d fallos)\n", codigo.c_str(), fallos ? "CON FALLOS" : "BIEN", fallos);
    return fallos == 0;
  }

  void medir() {
    for (std::size_t i = 0; i < mapas.size(); ++i) {
      if (mapas[i].tipo != TipoMapa::Minijuego && mapas[i].tipo != TipoMapa::DosJugadores) continue;
      Mapa m;
      std::string err;
      if (!cargarMapa(*disco, mapas[i].ruta, m, err)) continue;
      std::string motivo;
      const bool sencillo = binReescribible(m.bin, motivo);
      int c48 = -1, c47 = -1;
      for (std::size_t c = 0; c < m.clases.size(); ++c) { if (m.clases[c].claseId == 0x48) c48 = int(c); if (m.clases[c].claseId == 0x47) c47 = int(c); }
      int cajas = 0, bajo14 = 0, mx14 = -1;
      const std::uint32_t h14 = m.binCabecera[5];
      for (const auto& o : m.objetos) if (o.palabras[9] != 0) { ++cajas; if (std::uint32_t(o.indice) < h14) ++bajo14; }
      bool identico = false;
      std::size_t libre = 0;
      if (sencillo) {
        std::string e2;
        const auto rb = escribirBin(m, e2);
        identico = rb == m.bin;
        if (!identico) {
          std::size_t k = 0, nd = 0;
          for (; k < std::min(rb.size(), m.bin.size()); ++k) if (rb[k] != m.bin[k]) { if (nd < 6) logf("   diferencia en %zx: escrito %02x, disco %02x\n", k, rb[k], m.bin[k]); ++nd; }
          logf("   %zu bytes distintos; tamanos %zu / %zu\n", nd, rb.size(), m.bin.size());
        }
        libre = binLibre(m.bin);
        std::string e3;
        const bool igualDlf = escribirDlfCopia(m, m.bin, e3) == m.dlf;
        const auto pz = planificarZonas(m);
        int sinSitio = 0, suma = 0, zonas = 0;
        for (std::size_t s = 0; s < pz.salas.size(); ++s) { zonas += int(pz.regs[s].size()); suma += pz.libres(int(s)); sinSitio += pz.libres(int(s)) == 0; }
        logf("   zonas de contacto: %u de %u ids (+0x14 %u), %d registros en %zu salas; caben %d mas, %d salas sin sitio; WLDEMD.HOG reescrito identico: %s %s\n", pz.usadas, pz.tope,
             rd32(m.bin, 0x14), zonas, pz.salas.size(), std::min(suma, int(pz.tope) - int(pz.usadas)), sinSitio, escribirWld(m, pz) == m.wld ? "SI" : "NO", pz.error.c_str());        const std::size_t util = finUtilBin(m.bin), hueco = m.dlf.size() > 0x30 ? rd32(m.dlf, 0) - rd32(m.dlf, 0xc) : 0;
        const std::size_t libreDlf = m.dlf.size() > 0x30 ? m.dlf.size() - rd32(m.dlf, 0x2c) : 0;
        logf("   DLF.RFF %zu B: .BIN dentro en +%x, %zu B (util del .BIN %zu, iguales %s); reescrito identico: %s %s; libre al final %zu B (%zu objetos sin crecer)\n",
             m.dlf.size(), m.dlf.size() > 0x30 ? rd32(m.dlf, 0xc) : 0, hueco, util,
             (m.dlf.size() > 0x30 && util == hueco && std::equal(m.bin.begin(), m.bin.begin() + std::ptrdiff_t(util), m.dlf.begin() + rd32(m.dlf, 0xc))) ? "si" : "NO",
             igualDlf ? "SI" : "NO", e3.c_str(), libreDlf, libreDlf / 80);
      }
      (void)mx14;
      logf("== %s: %s%s  objetos %zu clases %zu  0x48 %s 0x47 %s  libre %zu B (%zu objetos)  con cajas quitadas %zu B (%zu objetos)  +0x14 %u +0x30 %08x  cajas/armas con indice < +0x14: %d  reescrito identico: %s\n",
           m.codigo.c_str(), sencillo ? "sencillo" : "NO sencillo: ", sencillo ? "" : motivo.c_str(), m.objetos.size(), m.clases.size(),
           c48 >= 0 ? "si" : "no", c47 >= 0 ? "si" : "no", libre, libre / 80, libre + std::size_t(cajas) * 80, (libre + std::size_t(cajas) * 80) / 80,
           h14, rd32(m.bin, 0x30), bajo14, sencillo ? (identico ? "SI" : "NO") : "-");

      for (const auto& o : m.objetos) {
        if (!esCaja(o)) continue;
        const auto l = ladosLibres(m, o.pos, miraDe(o), o.indice);
        logf("   frente caja %3d: mira %4d, lados libres %d%d%d%d, lo mas despejado %4d\n", o.indice, miraDe(o), l[0], l[1], l[2], l[3], miraDespejada(m, o.pos, true, o.indice));
      }

      for (const auto& o : m.objetos) {
        if (o.cat != Categoria::CajaArmas && o.cat != Categoria::ArmaSuelta && o.cat != Categoria::Salida) continue;
        double ys = 0; int sala = -1;
        if (sueloBajo(m, o.pos[0], o.pos[1], o.pos[2], ys, sala)) logf("   %-22s obj %3d +24 %05x  y %6d  suelo %7.1f  sobre el suelo %6.1f  sala %d (lista %s)\n", nombreCategoria(o.cat), o.indice, o.palabras[9], o.pos[1], ys, o.pos[1] - ys, sala,
                                                                       o.salas.empty() ? "-" : std::to_string(o.salas[0]).c_str());
        else logf("   %-22s obj %3d  sin suelo debajo\n", nombreCategoria(o.cat), o.indice);
      }
      if (const auto* t = salidasComprobadas(m.codigo)) {
        double suma = 0, mn = 1e9, mx = -1e9; int n = 0, sin = 0;
        for (const auto& p : *t) {
          double ys = 0; int sala = -1;
          if (!sueloBajo(m, p[0], p[1], p[2], ys, sala, 20)) { ++sin; continue; }
          const double dd = p[1] - ys; suma += dd; mn = std::min(mn, dd); mx = std::max(mx, dd); ++n;
        }
        logf("   salidas comprobadas: %zu, de pie sobre el suelo: media %.1f (%.1f..%.1f) en %d, sin suelo %d\n", t->size(), n ? suma / n : 0.0, mn, mx, n, sin);
      }
    }
  }

  void info() {
    for (std::size_t i = 0; i < mapas.size(); ++i) {
      Mapa m;
      std::string err;
      if (!cargarMapa(*disco, mapas[i].ruta, m, err)) continue;
      logf("== %s: DAT %d, %zu salas, %zu objetos, %zu clases, inicios %d, reapariciones %d, cajas %d, sueltas %d, personajes %d, puertas %d, objetos %d, logicos %d, jugador %d\n", m.codigo.c_str(),
           m.datModo, m.salas.size(), m.objetos.size(), m.clases.size(), m.contar(Categoria::Salida), m.contar(Categoria::Reaparicion), m.contar(Categoria::CajaArmas),
           m.contar(Categoria::ArmaSuelta), m.contar(Categoria::Personaje), m.contar(Categoria::Puerta), m.contar(Categoria::Objeto), m.contar(Categoria::Logico), m.jugador);
      for (std::size_t c = 0; c < m.clases.size(); ++c) {
        std::string tipos, cats;
        for (const auto& o : m.objetos) {
          if (o.tipo != c) continue;
          char b[16]; std::snprintf(b, sizeof b, "%x ", o.palabras[14]);
          if (tipos.find(b) == std::string::npos) tipos += b;
          const std::string cn = std::string(nombreCategoria(o.cat)) + "; ";
          if (cats.find(cn) == std::string::npos) cats += cn;
        }
        logf("   clase %2zu id %02x flags %04x %-12s %-12s usos %3d  +38: %s cat: %s\n", c, m.clases[c].claseId, m.clases[c].flags, m.clases[c].modelo.c_str(), m.clases[c].modelo2.c_str(), m.clases[c].usos, tipos.c_str(), cats.c_str());
      }
      if (m.tipo == TipoMapa::Minijuego || m.tipo == TipoMapa::DosJugadores)
        for (const auto& o : m.objetos)
          logf("   obj %3d clase %2u %-10s %-18s pos %6d %6d %6d +24 %08x +30 %08x +38 %08x +3c %08x salas %zu\n", o.indice, o.tipo, o.modelo.c_str(), nombreCategoria(o.cat),
               o.pos[0], o.pos[1], o.pos[2], o.palabras[9], o.palabras[12], o.palabras[14], o.palabras[15], o.salas.size());
    }
  }
};

static LONG WINAPI filtroFallo(EXCEPTION_POINTERS* e) {
  const auto base = reinterpret_cast<DWORD64>(GetModuleHandleW(nullptr));
  const auto dir = reinterpret_cast<DWORD64>(e->ExceptionRecord->ExceptionAddress);
  editor::logf("FALLO: excepcion %08lx en exe+%llx\n", e->ExceptionRecord->ExceptionCode, (unsigned long long)(dir - base));
  CONTEXT c = *e->ContextRecord;
  for (int i = 0; i < 32 && c.Rip; ++i) {
    DWORD64 img = 0;
    const auto* fe = RtlLookupFunctionEntry(c.Rip, &img, nullptr);
    editor::logf("  marco %2d: %s+%llx\n", i, img == base ? "exe" : "dll", (unsigned long long)(c.Rip - (img ? img : 0)));
    if (!fe) break;
    void* hd = nullptr; DWORD64 est = 0;
    RtlVirtualUnwind(UNW_FLAG_NHANDLER, img, c.Rip, const_cast<PRUNTIME_FUNCTION>(fe), &c, &hd, &est, nullptr);
  }
  return EXCEPTION_CONTINUE_SEARCH;
}

int main(int argc, char** argv) {
#ifdef _WIN32
  SetProcessDPIAware();
#endif
  Editor ed;
  ed.dirExe = [&] { char* b = SDL_GetBasePath(); fs::path p = b ? fs::path(b) : fs::current_path(); SDL_free(b); return p; }();
  archivoRegistro() = std::fopen((ed.dirExe / "sf3_editor_registro.txt").string().c_str(), "w");
  SetUnhandledExceptionFilter(filtroFallo);
  std::string mapaPedido, captura, selPedida, copiasArg, copiaPedida, pruebaPedida, herrPedida;
  std::vector<std::pair<bool, std::string>> cambiosObjeto;
  bool camPedida = false, hacerInfo = false, hacerMedir = false, clicPedido = false, guardarPedido = false, listaDibujos = false, cogerPedido = false;
  double camArg[5]{}, clic[2]{}, arrastre[4]{};
  int arrastrePedido = 0, soltar = 1;
  std::vector<std::array<float, 2>> pulsar;
  int w = 1600, h = 900;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    auto sig = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
    if (a == "--disco") ed.rutaDisco = sig();
    else if (a == "--mapa") mapaPedido = sig();
    else if (a == "--captura") captura = sig();
    else if (a == "--sel") selPedida = sig();
    else if (a == "--info") hacerInfo = true;
    else if (a == "--medir") hacerMedir = true;
    else if (a == "--copias") copiasArg = sig();
    else if (a == "--copia") copiaPedida = sig();
    else if (a == "--herr") herrPedida = sig();
    else if (a == "--guardar") guardarPedido = true;
    else if (a == "--dibujos") listaDibujos = true;
    else if (a == "--coger") cogerPedido = std::sscanf(sig().c_str(), "%lf,%lf", &clic[0], &clic[1]) == 2;
    else if (a == "--contenido") ed.contenidoCaja = ed.contenidoArma = std::uint32_t(std::strtoul(sig().c_str(), nullptr, 0));
    else if (a == "--quitar-objeto" || a == "--mover-objeto") cambiosObjeto.push_back({a == "--quitar-objeto", sig()});
    else if (a == "--prueba-copia") pruebaPedida = sig();
    else if (a == "--sin-llenar") ed.pruebaLlenar = false;
    else if (a == "--tam") std::sscanf(sig().c_str(), "%dx%d", &w, &h);
    else if (a == "--clic") clicPedido = std::sscanf(sig().c_str(), "%lf,%lf", &clic[0], &clic[1]) == 2;
    else if (a == "--pulsar") { float x = 0, y = 0; if (std::sscanf(sig().c_str(), "%f,%f", &x, &y) == 2) pulsar.push_back({x, y}); }
    else if (a == "--arrastrar") arrastrePedido = std::sscanf(sig().c_str(), "%lf,%lf,%lf,%lf,%d", &arrastre[0], &arrastre[1], &arrastre[2], &arrastre[3], &soltar) >= 4;
    else if (a == "--cam") camPedida = std::sscanf(sig().c_str(), "%lf,%lf,%lf,%lf,%lf", &camArg[0], &camArg[1], &camArg[2], &camArg[3], &camArg[4]) == 5;
  }
  if (SDL_Init(SDL_INIT_VIDEO) != 0) { logf("SDL: %s\n", SDL_GetError()); return 1; }
  if (ed.rutaDisco.empty()) ed.rutaDisco = buscarDisco(ed.dirExe);
  if (ed.rutaDisco.empty()) ed.rutaDisco = buscarDisco(fs::current_path());
  if (ed.rutaDisco.empty()) {
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Editor de mapas de Syphon Filter 3",
                             "No se encontró el disco USA de Syphon Filter 3 (.cue) en esta carpeta ni en las de arriba.", nullptr);
    return 1;
  }
  logf("disco: %s\n", ed.rutaDisco.c_str());
  try {
    ed.disco = std::make_unique<sf::disc::Iso9660Image>(sf::disc::Iso9660Image::open(ed.rutaDisco));
  } catch (const std::exception& ex) {
    logf("disco: %s\n", ex.what());
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Editor de mapas de Syphon Filter 3", ex.what(), nullptr);
    return 1;
  }
  pakfs::init(ed.dirExe.string());
  if (pakfs::exists("mj/mapas_sf2.pak")) {
    try {
      auto b = ed.disco->readFile("FOG2/ARENA17.FOG"); const std::vector<std::byte> base(b.begin(), b.end());
      mapasSf2().carga("mj/mapas_sf2.pak", base, nullptr); mapasSf1b().carga("mj/mapas_sf1b.pak", base, nullptr);
    } catch (const std::exception&) {}
  }
  logf("mapas de SF2: %s; Georgia Street: %s\n", mapasSf2().ok() ? "20" : "no (falta data.pak)", mapasSf1b().ok() ? "si" : "no (falta data.pak)");
  ed.listar();
  ed.dirCopias = copiasArg.empty() ? ed.dirExe / "mapas_editor" : fs::path(copiasArg);
  ed.refrescarCopias();
  if (hacerInfo) { ed.info(); return 0; }
  if (hacerMedir) { ed.medir(); return 0; }

  for (int i = 1; i + 2 < argc; ++i) {
    if (std::string(argv[i]) != "--extraer") continue;
    try {
      const fs::path dst = argv[i + 2];
      fs::create_directories(dst);
      const std::string nombre = argv[i + 1];
      if (nombre.size() < 4 || nombre.substr(nombre.size() - 4) != ".FOG") {
        const auto d = ed.disco->readFile(nombre);
        if (std::FILE* f = std::fopen((dst / fs::path(nombre).filename()).string().c_str(), "wb")) { std::fwrite(d.data(), 1, d.size(), f); std::fclose(f); }
        logf("extraido %s (%zu bytes)\n", nombre.c_str(), d.size());
        return 0;
      }
      auto fog = FogArchive::parse(leerFog(*ed.disco, nombre));
      for (const auto& e : fog.entries()) {
        const auto d = fog.file(e.name);
        if (std::FILE* f = std::fopen((dst / e.name).string().c_str(), "wb")) { std::fwrite(d.data(), 1, d.size(), f); std::fclose(f); }
      }
      try {
        const auto dlf = fog.file("DLF.RFF");
        const auto a = le32(dlf, 0), b = le32(dlf, 4);
        if (a < b && b <= dlf.size()) {
          auto h = HogArchive::parse(copia(dlf.subspan(a, b - a)));
          if (std::FILE* f = std::fopen((dst / "DLF_modelos.txt").string().c_str(), "w")) {
            for (const auto& e : h.entries()) std::fprintf(f, "%s %zu\n", e.name.c_str(), e.size);
            std::fclose(f);
          }
        }
      } catch (const std::exception&) {}
      logf("extraido %s en %s\n", argv[i + 1], dst.string().c_str());
    } catch (const std::exception& ex) { logf("extraer %s: %s\n", argv[i + 1], ex.what()); }
    return 0;
  }

  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
  SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
  SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 4);
  ed.ventana = SDL_CreateWindow("Editor de mapas de Syphon Filter 3", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h,
                                SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | (captura.empty() ? SDL_WINDOW_MAXIMIZED : 0));
  if (!ed.ventana) {
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 0);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 0);
    ed.ventana = SDL_CreateWindow("Editor de mapas de Syphon Filter 3", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h,
                                  SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
  }
  if (!ed.ventana) { logf("ventana: %s\n", SDL_GetError()); return 1; }
  SDL_GLContext ctx = SDL_GL_CreateContext(ed.ventana);
  if (!ctx || !gladLoadGLLoader((GLADloadproc)SDL_GL_GetProcAddress)) { logf("OpenGL 3.3: %s\n", SDL_GetError()); return 1; }
  SDL_GL_MakeCurrent(ed.ventana, ctx);
  SDL_GL_SetSwapInterval(1);
  logf("GL: %s / %s\n", (const char*)glGetString(GL_VERSION), (const char*)glGetString(GL_RENDERER));
  glEnable(GL_MULTISAMPLE);

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  float escala = 1.0f;
  {
    float ddpi = 96;
    if (SDL_GetDisplayDPI(0, &ddpi, nullptr, nullptr) == 0 && ddpi > 0) escala = std::clamp(ddpi / 96.0f, 1.0f, 2.5f);
  }
  estilo::aplicar();
  ImGui::GetStyle().ScaleAllSizes(escala);
  estilo::cargarLetras(escala);
  ed.escalaUi = escala;
  ImGui_ImplSDL2_InitForOpenGL(ed.ventana, ctx);
  ImGui_ImplOpenGL3_Init("#version 330 core");

  ed.gpu.iniciar();

  int inicial = -1;
  for (int i = 0; i < int(ed.mapas.size()); ++i)
    if (ed.mapas[std::size_t(i)].codigo == mapaPedido || ed.mapas[std::size_t(i)].ruta == mapaPedido) inicial = i;
  if (inicial < 0 && !mapaPedido.empty()) logf("mapa pedido %s: no esta en el disco\n", mapaPedido.c_str());
  if (inicial < 0) for (int i = 0; i < int(ed.mapas.size()); ++i) if (ed.mapas[std::size_t(i)].codigo == "ARENA01") inicial = i;
  if (inicial >= 0) ed.abrir(inicial);
  if (!pruebaPedida.empty()) {
    const bool bien = ed.pruebaCopia(pruebaPedida);
    ImGui_ImplOpenGL3_Shutdown(); ImGui_ImplSDL2_Shutdown(); ImGui::DestroyContext();
    SDL_GL_DeleteContext(ctx); SDL_DestroyWindow(ed.ventana); SDL_Quit();
    return bien ? 0 : 2;
  }
  if (!copiaPedida.empty()) ed.abrirCopia(copiaPedida, true);
  if (ed.copia.abierta && ed.copia.binPropio)
    for (const auto& [quitar, arg] : cambiosObjeto) {
      int i = -1; std::int32_t p[3]{};
      if (quitar && arg == "todos") {
        for (int k = 0; k < int(ed.mapa.objetos.size()); ++k) if (esDecorado(ed.mapa.objetos[std::size_t(k)]) && ed.objetoEditable(ed.mapa.objetos[std::size_t(k)])) ed.quitarDecorado(k, true);
        continue;
      }
      const int n = std::sscanf(arg.c_str(), "%d,%d,%d,%d", &i, &p[0], &p[1], &p[2]);
      if (n != (quitar ? 1 : 4) || i < 0 || i >= int(ed.mapa.objetos.size()) || !esDecorado(ed.mapa.objetos[std::size_t(i)])) { logf("objeto que no vale: %s\n", arg.c_str()); continue; }
      ed.sel = {Seleccion::Objeto, i};
      if (quitar) ed.quitarDecorado(i, true); else { ed.antesDeCambiar(); ed.posicionSeleccion(p); }
    }
  if (listaDibujos && ed.copia.abierta) {
    const auto& v = imagenes(ed.mapa);
    for (std::size_t i = 0; i < v.size(); ++i) {
      const auto& x = v[i];
      std::string en;
      for (std::size_t s = 0; s < ed.mapa.salas.size(); ++s) if (paginaEnSala(ed.mapa, s, x.pag)) en += " " + std::to_string(s);
      logf("dibujo %zu: textura %d %d %d %d %d %d %d  mide %.0fx%.0f, usos %d%s%s %s salas%s\n", i, x.pag, x.fila, x.u, x.v, x.w, x.h, x.orient, x.mw, x.mh, x.usos, x.puerta ? ", puerta" : "",
           x.agujeros ? ", agujeros" : "", x.modelo.c_str(), en.c_str());
    }
  }
  if (guardarPedido && !arrastrePedido) {
    int nz = 0;
    const bool bien = ed.copia.abierta && ed.guardarCopia() && ed.comprobarZonas(nz);
    logf("guardar %s: %s\n", copiaPedida.c_str(), bien ? "bien" : "MAL");
    return bien ? 0 : 2;
  }
  if (ed.copia.abierta && ed.copia.binPropio)
    for (const auto& [n, h] : {std::pair{"piezas", Editor::Herramienta::Piezas}, {"muro", Editor::Herramienta::Muro}, {"negro", Editor::Herramienta::MuroNegro}, {"textura", Editor::Herramienta::MuroTextura}, {"caja", Editor::Herramienta::CajaMuro}, {"salida", Editor::Herramienta::Salida},
                               {"caja-armas", Editor::Herramienta::Caja}, {"arma", Editor::Herramienta::Arma}, {"chaleco", Editor::Herramienta::Chaleco}})
      if (herrPedida == n) ed.ponerHerramienta(h);
  if (camPedida) {
    for (int k = 0; k < 3; ++k) ed.cam.pos[k] = camArg[k];
    ed.cam.rumbo = camArg[3] * kPi / 180.0; ed.cam.cabeceo = camArg[4] * kPi / 180.0;
  }
  if (!selPedida.empty()) {
    int n = -1;
    if (std::sscanf(selPedida.c_str(), "sala:%d", &n) == 1 && n >= 0 && n < int(ed.mapa.salas.size())) ed.sel = {Seleccion::Sala, n};
    else if (std::sscanf(selPedida.c_str(), "objeto:%d", &n) == 1 && n >= 0 && n < int(ed.mapa.objetos.size())) ed.sel = {Seleccion::Objeto, n};
    else if (std::sscanf(selPedida.c_str(), "salida:%d", &n) == 1 && n >= 0 && n < int(ed.copia.salidas.size())) ed.sel = {Seleccion::SalidaLinea, n};
    else if (std::sscanf(selPedida.c_str(), "muro:%d", &n) == 1 && n >= 0 && n < int(ed.mapa.geo.muros.size())) ed.sel = {Seleccion::Muro, n};
    else if (selPedida.rfind("modelo:", 0) == 0)
      for (const auto& o : ed.mapa.objetos) if (o.modelo == selPedida.substr(7)) { ed.sel = {Seleccion::Objeto, o.indice}; break; }
    if (ed.sel.tipo != Seleccion::Nada) { float c[6]; if (ed.cajaSeleccion(c)) ed.cam.encuadrar(c, false); }
  }

  Uint64 ant = SDL_GetPerformanceCounter();
  int cuadro = 0, capturas = 0;
  double fpsAcum = 0;
  int fpsN = 0;
  while (!ed.salir) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      ImGui_ImplSDL2_ProcessEvent(&e);
      ed.evento(e);
    }
    const Uint64 ahora = SDL_GetPerformanceCounter();
    const double dt = std::min(0.1, double(ahora - ant) / double(SDL_GetPerformanceFrequency()));
    ant = ahora;
    fpsAcum += dt; ++fpsN;
    if (fpsAcum > 0.5) {
      ed.fps = fpsN / fpsAcum; fpsAcum = 0; fpsN = 0;
      static double ultimoLog = 0;
      if (ImGui::GetTime() - ultimoLog > 10) { ultimoLog = ImGui::GetTime(); logf("ritmo: %.0f fps, ventana %dx%d, vista %dx%d\n", ed.fps, ed.W, ed.H, ed.VW, ed.VH); }
    }
    SDL_GL_GetDrawableSize(ed.ventana, &ed.W, &ed.H);
    ed.moverCamara(dt);

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL2_NewFrame();
    if (cuadro / 20 < int(pulsar.size())) {
      const auto& q = pulsar[std::size_t(cuadro / 20)];
      io.AddMousePosEvent(q[0], q[1]);
      if (cuadro % 20 == 4) io.AddMouseButtonEvent(0, true);
      if (cuadro % 20 == 6) io.AddMouseButtonEvent(0, false);
    }
    ImGui::NewFrame();

    {
      int mx, my;
      SDL_GetMouseState(&mx, &my);
      const bool enVista = !io.WantCaptureMouse && !ed.mirando && ed.mapaActual >= 0 && ed.enVista3D(mx, my);
      const bool piezas = ed.copia.abierta && ed.herr == Editor::Herramienta::Piezas;
      if (piezas && enVista) { ed.encima = {}; ed.bajoRatonPiezas(mx, my); }
      else if (piezas) { ed.encima = {}; ed.carasEncima.clear(); ed.caraEncima = -1; }
      else if (enVista && !ed.arrastrando) ed.encima = ed.elegir(mx, my);
      else if (!ed.arrastrando) ed.encima = {};
      ed.hayFantasma = enVista && ed.copia.abierta && ed.herr != Editor::Herramienta::Elegir && !piezas &&
                       !ed.cogiendo && (ed.esMuro(ed.herr) ? ed.puntoMuro(mx, my, ed.fantasma, ed.salaFantasma) : ed.sueloBajoRaton(mx, my, ed.fantasma, ed.salaFantasma));
      if (ed.apuntando) { std::memcpy(ed.fantasma, ed.puntoApunte, sizeof ed.fantasma); ed.salaFantasma = ed.salaApunte; ed.hayFantasma = true; }
      ed.sobreTirador = enVista && !ed.arrastrando && ed.enTirador(mx, my);
      if (ed.hayFantasma || ed.girando || ed.sobreTirador || (ed.cogiendo && enVista)) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
      else if (ed.arrastrando && ed.arrastreGuardado) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
    }
    if (arrastrePedido && cuadro == 2) {
      if (ed.herr == Editor::Herramienta::Elegir) { ed.girando = ed.enTirador(arrastre[0], arrastre[1]); ed.giroGuardado = false; logf("arrastrar: %s\n", ed.girando ? "la flecha de lo elegido" : "ahi no hay flecha"); }
      else logf("arrastrar: %s\n", ed.pulsarPoner(arrastre[0], arrastre[1]) ? "puesto en el suelo" : "ahi no hay suelo");
      ed.moverGesto(arrastre[2], arrastre[3], false);
      if (soltar) ed.soltarGesto(false);
      if (ed.selGirable()) logf("elegido: %d %d, mira a %d\n", int(ed.sel.tipo), ed.sel.indice, ed.miraSel());
      if (guardarPedido) ed.guardarCopia();
    }
    if (cogerPedido && cuadro == 2) ed.cogerTextura(clic[0], clic[1]);
    if (clicPedido && cuadro == 2 && ed.herr == Editor::Herramienta::Piezas) { ed.clicPiezas(clic[0], clic[1], false); logf("clic en piezas: %zu caras\n", ed.carasSel.size()); }
    else if (clicPedido && cuadro == 2) { ed.sel = ed.elegir(clic[0], clic[1]); logf("clic %.0f,%.0f -> %d %d\n", clic[0], clic[1], int(ed.sel.tipo), ed.sel.indice); }
    ed.interfaz();
    ImGui::Render();
    ed.dibujarMundo();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    ++cuadro;
    if (!captura.empty() && cuadro == 8 + 20 * int(pulsar.size())) { glFinish(); guardarCaptura(captura, ed.W, ed.H); break; }
    if (ed.pedirCaptura) {
      ed.pedirCaptura = false;
      char b[64];
      std::snprintf(b, sizeof b, "captura_editor_%02d.bmp", capturas++);
      glFinish();
      guardarCaptura((ed.dirExe / b).string(), ed.W, ed.H);
      ed.avisar(std::string("Imagen guardada: ") + b);
    }
    SDL_GL_SwapWindow(ed.ventana);
  }
  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplSDL2_Shutdown();
  ImGui::DestroyContext();
  SDL_GL_DeleteContext(ctx);
  SDL_DestroyWindow(ed.ventana);
  SDL_Quit();
  return 0;
}

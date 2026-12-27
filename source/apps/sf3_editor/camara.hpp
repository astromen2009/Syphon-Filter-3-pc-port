#pragma once

#include <algorithm>
#include <cmath>

namespace editor {

constexpr double kPi = 3.14159265358979323846;

struct Camara {
  double pos[3]{};
  double rumbo = 0, cabeceo = 0;
  double fov = 60.0;
  double cerca = 8.0, lejos = 200000.0;
  double velocidad = 3000.0;

  bool viajando = false;
  double desde[5]{}, hasta[5]{}, t = 0, dur = 0.35;

  void base(double f[3], double r[3], double u[3]) const {
    f[0] = std::sin(rumbo) * std::cos(cabeceo); f[1] = -std::sin(cabeceo); f[2] = std::cos(rumbo) * std::cos(cabeceo);
    r[0] = std::cos(rumbo); r[1] = 0; r[2] = -std::sin(rumbo);

    u[0] = f[1] * r[2] - f[2] * r[1]; u[1] = f[2] * r[0] - f[0] * r[2]; u[2] = f[0] * r[1] - f[1] * r[0];
    if (u[1] > 0) for (int k = 0; k < 3; ++k) u[k] = -u[k];
  }

  void mvp(double aspecto, float out[16]) const {
    double f[3], r[3], u[3];
    base(f, r, u);
    const double tf = 1.0 / std::tan(fov * kPi / 360.0);
    double V[16] = {r[0], r[1], r[2], 0, u[0], u[1], u[2], 0, -f[0], -f[1], -f[2], 0, 0, 0, 0, 1};
    for (int i = 0; i < 3; ++i) V[i * 4 + 3] = -(V[i * 4] * pos[0] + V[i * 4 + 1] * pos[1] + V[i * 4 + 2] * pos[2]);
    const double n = cerca, fa = lejos;
    double P[16] = {tf / aspecto, 0, 0, 0, 0, tf, 0, 0, 0, 0, (fa + n) / (n - fa), 2 * fa * n / (n - fa), 0, 0, -1, 0};
    for (int row = 0; row < 4; ++row)
      for (int col = 0; col < 4; ++col) {
        double s = 0;
        for (int k = 0; k < 4; ++k) s += P[row * 4 + k] * V[k * 4 + col];
        out[col * 4 + row] = float(s);
      }
  }

  void rayo(double px, double py, int w, int h, double o[3], double d[3]) const {
    double f[3], r[3], u[3];
    base(f, r, u);
    const double tf = std::tan(fov * kPi / 360.0);
    const double nx = (2.0 * px / std::max(w, 1) - 1.0) * tf * double(w) / std::max(h, 1);
    const double ny = (1.0 - 2.0 * py / std::max(h, 1)) * tf;
    double l = 0;
    for (int k = 0; k < 3; ++k) { d[k] = f[k] + r[k] * nx + u[k] * ny; l += d[k] * d[k]; }
    l = std::sqrt(l);
    for (int k = 0; k < 3; ++k) { d[k] /= l; o[k] = pos[k]; }
  }

  bool proyectar(const double p[3], int w, int h, double& sx, double& sy, double* prof = nullptr) const {
    double f[3], r[3], u[3];
    base(f, r, u);
    const double d[3] = {p[0] - pos[0], p[1] - pos[1], p[2] - pos[2]};
    const double z = d[0] * f[0] + d[1] * f[1] + d[2] * f[2];
    if (z < cerca) return false;
    const double x = d[0] * r[0] + d[1] * r[1] + d[2] * r[2];
    const double y = d[0] * u[0] + d[1] * u[1] + d[2] * u[2];
    const double tf = std::tan(fov * kPi / 360.0);
    sx = (x / (z * tf * double(w) / std::max(h, 1)) + 1.0) * 0.5 * w;
    sy = (1.0 - y / (z * tf)) * 0.5 * h;
    if (prof) *prof = z;
    return true;
  }

  void viajar(const double p[3], double rb, double cb) {
    desde[0] = pos[0]; desde[1] = pos[1]; desde[2] = pos[2]; desde[3] = rumbo; desde[4] = cabeceo;
    hasta[0] = p[0]; hasta[1] = p[1]; hasta[2] = p[2];
    hasta[3] = rumbo + std::remainder(rb - rumbo, 2 * kPi); hasta[4] = cb;
    t = 0; viajando = true;
  }
  void avanzarViaje(double dt) {
    if (!viajando) return;
    t += dt;
    double k = std::clamp(t / dur, 0.0, 1.0);
    k = 1.0 - (1.0 - k) * (1.0 - k) * (1.0 - k);
    for (int i = 0; i < 3; ++i) pos[i] = desde[i] + (hasta[i] - desde[i]) * k;
    rumbo = desde[3] + (hasta[3] - desde[3]) * k;
    cabeceo = desde[4] + (hasta[4] - desde[4]) * k;
    if (t >= dur) viajando = false;
  }

  void encuadrar(const float* c, bool suave = true) {
    const double cx = (c[0] + c[3]) * 0.5, cy = (c[1] + c[4]) * 0.5, cz = (c[2] + c[5]) * 0.5;
    const double dx = c[3] - c[0], dy = c[4] - c[1], dz = c[5] - c[2];
    const double radio = std::max(60.0, 0.5 * std::sqrt(dx * dx + dy * dy + dz * dz));
    const double dist = radio / std::sin(fov * kPi / 360.0) * 1.25;
    double f[3], r[3], u[3];
    base(f, r, u);
    const double p[3] = {cx - f[0] * dist, cy - f[1] * dist, cz - f[2] * dist};
    if (suave) viajar(p, rumbo, cabeceo);
    else { pos[0] = p[0]; pos[1] = p[1]; pos[2] = p[2]; }
  }

  void vistaGeneral(const float mn[3], const float mx[3], bool suave) {
    const double ext = std::max({double(mx[0] - mn[0]), double(mx[2] - mn[2]), 2000.0});
    const double p[3] = {(mn[0] + mx[0]) * 0.5, mn[1] - ext * 0.45, mn[2] - ext * 0.35};
    if (suave) viajar(p, 0.0, -0.75);
    else { pos[0] = p[0]; pos[1] = p[1]; pos[2] = p[2]; rumbo = 0; cabeceo = -0.75; }
  }
};

}

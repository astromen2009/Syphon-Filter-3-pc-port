#pragma once

#include <cstdint>
#include <cstdio>
#include <algorithm>

struct PortReloj {
  static constexpr int kPasosSegundo = 20;
  static constexpr int kPasosRojo = 0x4b0;
  int pasos = 0;
  char texto[16] = "00:00:00";

  void poner(double quedan) {
    const int p = std::max(0, static_cast<int>(quedan * kPasosSegundo + 0.999));
    if (p == pasos && listo_) return;
    pasos = p; listo_ = true;
    const int min = p / (60 * kPasosSegundo), resto = p % (60 * kPasosSegundo), seg = resto / kPasosSegundo;
    const int cen = p > 0 ? (resto % kPasosSegundo) * 5 + azar5() : 0;
    std::snprintf(texto, sizeof texto, "%02d:%02d:%02d", std::min(min, 99), seg, cen);
  }
  bool rojo() const { return pasos <= kPasosRojo; }

 private:
  bool listo_ = false;
  std::uint32_t semilla_ = 1;
  int azar5() { semilla_ = semilla_ * 0x41c64e6du + 0x3039u; return static_cast<int>(((semilla_ >> 16) & 0x7fffu) % 5u); }
};

#pragma once
#include <atomic>
#include <cstdint>
#include <cstdlib>
inline std::atomic<unsigned> g_envGen{1};
inline const char* envC(const char* k) {
  struct E { const char* k; unsigned gen; const char* v; };
  static thread_local E tab[2048];
  const unsigned g = g_envGen.load(std::memory_order_relaxed);
  std::size_t i = (reinterpret_cast<std::uintptr_t>(k) >> 2) & 2047u;
  for (std::size_t n = 0; n < 2048; ++n, i = (i + 1) & 2047u) {
    E& e = tab[i];
    if (e.k == k) { if (e.gen != g) { e.v = std::getenv(k); e.gen = g; } return e.v; }
    if (!e.k) { e.k = k; e.gen = g; e.v = std::getenv(k); return e.v; }
  }
  return std::getenv(k);
}
inline void envCambiado() { g_envGen.fetch_add(1, std::memory_order_relaxed); }

#pragma once
// std::lround exacto y rapido. En Windows std::lround es una llamada a la biblioteca (ucrtbase) que tarda ~10-20 ns y el
// dibujo la hacia decenas de miles de veces por cuadro (un tercio del tiempo del hilo de dibujo). Mismo resultado: redondeo al mas
// cercano, las mitades alejandose de cero (x - trunc(x) es exacto en coma flotante).
#include <cmath>
#if defined(__cplusplus)
__attribute__((always_inline)) inline long sf3_lround(double x) {
  if (!(x > -2147483000.0 && x < 2147483000.0)) return std::lround(x);
  const int t = static_cast<int>(x);
  const double d = x - static_cast<double>(t);
  return static_cast<long>(t + (d >= 0.5) - (d <= -0.5));
}
#endif

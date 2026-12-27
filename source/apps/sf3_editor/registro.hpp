#pragma once

#include <cstdarg>
#include <cstdio>

namespace editor {

inline std::FILE*& archivoRegistro() {
  static std::FILE* f = nullptr;
  return f;
}

inline void logf(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
inline void logf(const char* fmt, ...) {
  va_list a;
  va_start(a, fmt);
  if (std::FILE* f = archivoRegistro()) {
    va_list b;
    va_copy(b, a);
    std::vfprintf(f, fmt, b);
    va_end(b);
    std::fflush(f);
  }
  std::vfprintf(stderr, fmt, a);
  va_end(a);
}

}

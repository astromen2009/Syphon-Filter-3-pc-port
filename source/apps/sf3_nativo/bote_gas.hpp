#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nat {

struct BoteGas { std::vector<std::byte> gmd; std::vector<std::uint16_t> pix; static constexpr int kW = 128, kH = 64; };

inline BoteGas hazBoteGas() {
  struct P { double x, y, z; }; struct T { int v[3], n[3], u[3], w[3]; };
  std::vector<P> V, N; std::vector<T> L; constexpr int K = 12; constexpr double kPi = 3.14159265358979;
  auto cara = [&](int a, int b, int c, int na, int nb, int nc, int ua, int wa, int ub, int wb, int uc, int wc) {
    const P &p = V[std::size_t(a)], &q = V[std::size_t(b)], &r = V[std::size_t(c)], &n = N[std::size_t(na)]; const double ux = q.x - p.x, uy = q.y - p.y, uz = q.z - p.z, vx = r.x - p.x, vy = r.y - p.y, vz = r.z - p.z;
    const double d = (uy * vz - uz * vy) * n.x + (uz * vx - ux * vz) * n.y + (ux * vy - uy * vx) * n.z; if (std::fabs(d) < 1e-6) return;
    if (d < 0) L.push_back({{a, b, c}, {na, nb, nc}, {ua, ub, uc}, {wa, wb, wc}}); else L.push_back({{a, c, b}, {na, nc, nb}, {ua, uc, ub}, {wa, wc, wb}}); };

  struct R { double r, y; }; static constexpr R pf[] = {{0, 80}, {33, 80}, {41, 72}, {41, -34}, {33, -43}, {15, -46}, {15, -57}, {20, -59}, {20, -73}, {13, -79}, {0, -79}};
  static constexpr int fl[][2] = {{49, 54}, {49, 54}, {47, 0}, {49, 54}, {49, 54}, {57, 62}, {57, 62}, {57, 62}, {57, 62}, {57, 62}};
  constexpr int nP = int(sizeof pf / sizeof pf[0]);
  for (const auto& p : pf) for (int k = 0; k < K; ++k) { const double a = 2 * kPi * k / K; V.push_back({std::round(p.r * std::cos(a)), p.y, std::round(p.r * std::sin(a))}); }
  for (int s = 0; s + 1 < nP; ++s) { const double dr = pf[s + 1].r - pf[s].r, dy = pf[s + 1].y - pf[s].y, l = std::hypot(dr, dy), nr = -dy / l, ny = dr / l; const int n0 = int(N.size());
    for (int k = 0; k < K; ++k) { const double a = 2 * kPi * k / K; N.push_back({nr * std::cos(a), ny, nr * std::sin(a)}); }
    for (int k = 0; k < K; ++k) { const int k1 = (k + 1) % K, a = s * K + k, b = s * K + k1, c = a + K, d = b + K, u0 = std::min(127, 128 * k / K), u1 = std::min(127, 128 * (k + 1) / K), w0 = fl[s][0], w1 = fl[s][1];
      cara(a, b, d, n0 + k, n0 + k1, n0 + k1, u0, w0, u1, w0, u1, w1); cara(a, d, c, n0 + k, n0 + k1, n0 + k, u0, w0, u1, w1, u0, w1); } }

  static constexpr double pl[3][2] = {{14, -76}, {50, -66}, {50, 14}}; const int n0 = int(N.size()), v0 = int(V.size());
  for (const auto& q : pl) for (const double g : {0.0, 6.0}) for (const double z : {-7.0, 7.0}) V.push_back({q[0] - g * (q[1] > -70 ? 1.0 : 0.0), q[1] + (q[1] > -70 ? 0.0 : g), z});
  N.push_back({0, 0, -1}); N.push_back({0, 0, 1}); N.push_back({0.27, -0.96, 0}); N.push_back({-0.27, 0.96, 0}); N.push_back({1, 0, 0}); N.push_back({-1, 0, 0}); N.push_back({0, 1, 0});
  auto q4 = [&](int a, int b, int c, int d, int n) { cara(v0 + a, v0 + b, v0 + c, n0 + n, n0 + n, n0 + n, 2, 57, 12, 57, 12, 62); cara(v0 + a, v0 + c, v0 + d, n0 + n, n0 + n, n0 + n, 2, 57, 12, 62, 2, 62); };
  for (int s = 0; s < 2; ++s) { const int b = s * 4; q4(b + 0, b + 1, b + 5, b + 4, s ? 4 : 2); q4(b + 2, b + 3, b + 7, b + 6, s ? 5 : 3); q4(b + 0, b + 2, b + 6, b + 4, 0); q4(b + 1, b + 3, b + 7, b + 5, 1); }
  q4(8, 9, 11, 10, 6);
  BoteGas o; auto& g = o.gmd; auto w16 = [&](int v) { g.push_back(std::byte(v & 255)); g.push_back(std::byte(v >> 8 & 255)); }; auto w32 = [&](std::uint32_t v) { w16(int(v & 0xffffu)); w16(int(v >> 16)); };
  w32(0x7bu); const int vo = 0x18 + int(L.size()) * 16; w16(int(L.size())); w16(vo); w16(vo + int(V.size()) * 4); for (const int v : {-41, -79, -41, 50, 80, 41, 0}) w16(v);
  for (const auto& t : L) { auto uv = [&](int i) { return std::uint32_t(t.u[i]) | std::uint32_t(t.w[i]) << 8; }; auto tr = [](const int* v) { return std::uint32_t(v[0]) | std::uint32_t(v[1]) << 8 | std::uint32_t(v[2]) << 16; };
    w32(uv(0) | 156u << 16); w32(uv(1) | uv(2) << 16); w32(tr(t.v) | 31u << 24); w32(tr(t.n)); }
  for (const auto& p : V) w32((std::uint32_t(int(p.x)) & 0x3ffu) | (std::uint32_t(int(p.y)) & 0x3ffu) << 10 | (std::uint32_t(int(p.z)) & 0xfffu) << 20);
  for (const auto& n : N) { for (const double c : {n.x, n.y, n.z}) g.push_back(std::byte(std::uint8_t(std::int8_t(std::lround(c * 64.0))))); g.push_back(std::byte{}); }
  static constexpr std::uint8_t letra[3][7] = {{14, 17, 16, 23, 17, 17, 14}, {14, 17, 17, 31, 17, 17, 17}, {15, 16, 16, 14, 1, 1, 30}};
  o.pix.resize(std::size_t(BoteGas::kW * BoteGas::kH));
  for (int y = 0; y < BoteGas::kH; ++y) for (int x = 0; x < BoteGas::kW; ++x) { int r = 104, v = 118, b = 98; const int gr = (x * 73 + y * 151 + x * y * 7) % 9 - 4;
    if (y >= 12 && y < 27) { r = 226; v = 186; b = 40; if (y == 12 || y == 26) { r = 60; v = 52; b = 22; } const int xx = x % 64 - 23, yy = y - 16; if (xx >= 0 && xx < 18 && yy >= 0 && yy < 7 && xx % 6 < 5 && letra[xx / 6][yy] >> (4 - xx % 6) & 1) { r = 34; v = 32; b = 26; } }
    else if (y >= 48 && y < 56) { r = 158; v = 162; b = 156; } else if (y >= 56) { r = 92; v = 94; b = 98; }
    auto c5 = [&](int c) { return std::uint16_t(std::clamp(c + gr, 8, 255) >> 3); }; o.pix[std::size_t(y * BoteGas::kW + x)] = std::uint16_t(c5(r) | c5(v) << 5 | c5(b) << 10); }
  return o;
}
}

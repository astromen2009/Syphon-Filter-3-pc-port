#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <streambuf>
#include <string>
#include <vector>

namespace pakfs {

struct Entry { std::string pak; std::uint64_t off = 0, size = 0; std::string name; };

struct State {
  std::string base;
  std::vector<std::string> up;
  std::map<std::string, Entry> index;
  std::vector<std::string> mounted;
  bool ready = false;
};
inline State& st() { static State s; return s; }

inline std::string norm(std::string p) {
  std::replace(p.begin(), p.end(), '\\', '/');
  return p;
}
inline std::string lower(std::string s) {
  for (auto& c : s) if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
  return s;
}

inline bool mount(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return false;
  char hdr[16];
  if (!f.read(hdr, 16) || std::memcmp(hdr, "SF3PAK01", 8)) return false;
  std::uint32_t n; std::memcpy(&n, hdr + 8, 4);
  for (std::uint32_t i = 0; i < n; ++i) {
    std::uint16_t l = 0;
    if (!f.read(reinterpret_cast<char*>(&l), 2)) return false;
    std::string name(l, '\0');
    Entry e; e.pak = path;
    if (!f.read(name.data(), l) || !f.read(reinterpret_cast<char*>(&e.off), 8) || !f.read(reinterpret_cast<char*>(&e.size), 8)) return false;
    e.name = norm(name);
    st().index.emplace(lower(e.name), e);
  }
  st().mounted.push_back(path);
  return true;
}

inline constexpr const char* kDeAntes[] = {"armas.pak", "m_media.pak", "personajes.pak", "multijugador.pak"};
inline void init(const std::string& exeDir, bool origen = false) {
  auto& s = st();
  if (s.ready) return;
  s.ready = true;
  std::string b = norm(exeDir);
  while (!b.empty() && b.back() == '/') b.pop_back();
  s.base = b.empty() ? std::string() : b + "/";
  std::string cur = b;
  for (int i = 0; i < 3; ++i) {
    const auto par = norm(std::filesystem::path(cur).parent_path().string());
    if (par.empty() || par == cur) break;
    s.up.push_back(par + "/"); cur = par;
  }
  auto busca = [&](const char* p) { if (mount(s.base + p)) return true; for (const auto& d : s.up) if (mount(d + p)) return true; return false; };
  busca("idiomas.pak");

  if (origen) { for (const char* p : kDeAntes) busca(p); busca("data.pak"); }
  else if (!busca("data.pak")) for (const char* p : kDeAntes) busca(p);
}

inline std::string rel(const std::string& path) {
  std::string p = norm(path);
  const auto& s = st();
  if (!s.base.empty() && lower(p).rfind(lower(s.base), 0) == 0) return p.substr(s.base.size());
  for (const auto& d : s.up) if (lower(p).rfind(lower(d), 0) == 0) return p.substr(d.size());
  while (p.rfind("./", 0) == 0) p.erase(0, 2);
  return p;
}

inline std::string loosePath(const std::string& path) {
  std::error_code ec;
  if (std::filesystem::exists(path, ec)) return path;
  const auto& s = st();
  const std::string r = rel(path);
  for (const auto& d : s.up) if (std::filesystem::exists(d + r, ec)) return d + r;
  return {};
}

inline const Entry* find(const std::string& path) {
  const auto it = st().index.find(lower(rel(path)));
  return it == st().index.end() ? nullptr : &it->second;
}

inline bool exists(const std::string& path) { return !loosePath(path).empty() || find(path) != nullptr; }

inline std::vector<std::string> list(const std::string& dir, bool recursive = true) {
  std::vector<std::string> out;
  std::map<std::string, bool> seen;
  std::error_code ec;
  if (const auto lp = loosePath(dir); !lp.empty() && std::filesystem::is_directory(lp, ec)) {
    const std::filesystem::path root = lp;
    auto take = [&](const std::filesystem::directory_entry& e) {
      if (!e.is_regular_file(ec)) return;
      const std::string r = norm(std::filesystem::relative(e.path(), root, ec).generic_string());
      if (ec || r.empty()) return;
      if (seen.emplace(lower(r), true).second) out.push_back(r);
    };
    if (recursive) { for (auto it = std::filesystem::recursive_directory_iterator(root, ec); !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) take(*it); }
    else { for (auto it = std::filesystem::directory_iterator(root, ec); !ec && it != std::filesystem::directory_iterator(); it.increment(ec)) take(*it); }
  }
  std::string pre = lower(rel(dir));
  while (!pre.empty() && pre.back() == '/') pre.pop_back();
  pre += '/';
  for (const auto& [k, e] : st().index) {
    if (k.rfind(pre, 0) != 0) continue;
    const std::string r = e.name.substr(pre.size());
    if (r.empty() || (!recursive && r.find('/') != std::string::npos)) continue;
    if (seen.emplace(lower(r), true).second) out.push_back(r);
  }
  return out;
}

inline std::string dataPath(const std::string& relName) {
  std::error_code ec;
  const auto& s = st();
  if (std::filesystem::exists(s.base + relName, ec)) return s.base + relName;
  for (const auto& d : s.up) if (std::filesystem::exists(d + relName, ec)) return d + relName;
  return s.base + relName;
}

inline bool looseDir(const std::string& path) {
  const auto p = loosePath(path);
  std::error_code ec;
  return !p.empty() && std::filesystem::is_directory(p, ec);
}

template <class V> inline bool read(const std::string& path, V& out, std::uint64_t maxSize = ~0ull) {
  out.clear();
  if (const auto lp = loosePath(path); !lp.empty()) {
    std::ifstream f(lp, std::ios::binary);
    if (!f) return false;
    f.seekg(0, std::ios::end);
    const auto z = std::uint64_t(f.tellg());
    if (z > maxSize) return false;
    f.seekg(0);
    out.resize(std::size_t(z));
    return z == 0 || bool(f.read(reinterpret_cast<char*>(out.data()), std::streamsize(z)));
  }
  const Entry* e = find(path);
  if (!e || e->size > maxSize) return false;
  std::ifstream f(e->pak, std::ios::binary);
  if (!f) return false;
  f.seekg(std::streamoff(e->off));
  out.resize(std::size_t(e->size));
  return e->size == 0 || bool(f.read(reinterpret_cast<char*>(out.data()), std::streamsize(e->size)));
}

class SubBuf : public std::streambuf {
 public:
  SubBuf(const std::string& pak, std::uint64_t off, std::uint64_t size) : f_(pak, std::ios::binary), off_(off), size_(size) {}
  bool ok() const { return bool(f_); }
 protected:
  int_type underflow() override {
    if (pos_ >= size_) return traits_type::eof();
    const auto n = std::min<std::uint64_t>(sizeof buf_, size_ - pos_);
    f_.clear(); f_.seekg(std::streamoff(off_ + pos_));
    if (!f_.read(buf_, std::streamsize(n))) return traits_type::eof();
    setg(buf_, buf_, buf_ + n);
    pos_ += n;
    return traits_type::to_int_type(buf_[0]);
  }
  pos_type seekoff(off_type o, std::ios_base::seekdir dir, std::ios_base::openmode) override {
    const std::int64_t cur = std::int64_t(pos_) - std::int64_t(egptr() - gptr());
    std::int64_t t = dir == std::ios_base::beg ? o : dir == std::ios_base::cur ? cur + o : std::int64_t(size_) + o;
    if (t < 0 || std::uint64_t(t) > size_) return pos_type(off_type(-1));
    pos_ = std::uint64_t(t); setg(buf_, buf_, buf_);
    return pos_type(t);
  }
  pos_type seekpos(pos_type p, std::ios_base::openmode m) override { return seekoff(off_type(p), std::ios_base::beg, m); }
 private:
  std::ifstream f_;
  std::uint64_t off_, size_, pos_ = 0;
  char buf_[1 << 16];
};
class SubStream : public std::istream {
 public:
  SubStream(const std::string& pak, std::uint64_t off, std::uint64_t size) : std::istream(nullptr), buf_(pak, off, size) { rdbuf(&buf_); if (!buf_.ok()) setstate(std::ios::failbit); }
 private:
  SubBuf buf_;
};

inline std::unique_ptr<std::istream> open(const std::string& path) {
  if (const auto lp = loosePath(path); !lp.empty()) {
    auto f = std::make_unique<std::ifstream>(lp, std::ios::binary);
    if (!*f) return nullptr;
    return f;
  }
  if (const Entry* e = find(path)) {
    auto s = std::make_unique<SubStream>(e->pak, e->off, e->size);
    if (!*s) return nullptr;
    return s;
  }
  return nullptr;
}

struct Pieza { std::string name, src; std::uint64_t off = 0, size = 0; };
inline bool writePak(const std::string& out, const std::vector<Pieza>& files, std::string& msg) {
  std::uint64_t off = 16;
  for (const auto& f : files) off += 2 + f.name.size() + 16;
  const std::string tmp = out + ".tmp";
  std::ofstream o(tmp, std::ios::binary);
  if (!o) { msg += "no se pudo escribir " + out + "\n"; return false; }
  o.write("SF3PAK01", 8);
  const std::uint32_t n = std::uint32_t(files.size()), z = 0;
  o.write(reinterpret_cast<const char*>(&n), 4); o.write(reinterpret_cast<const char*>(&z), 4);
  for (const auto& f : files) {
    const std::uint16_t l = std::uint16_t(f.name.size());
    o.write(reinterpret_cast<const char*>(&l), 2); o.write(f.name.data(), l);
    o.write(reinterpret_cast<const char*>(&off), 8); o.write(reinterpret_cast<const char*>(&f.size), 8);
    off += f.size;
  }
  std::vector<char> buf(1 << 20);
  for (const auto& f : files) {
    std::ifstream in(f.src, std::ios::binary); in.seekg(std::streamoff(f.off));
    for (std::uint64_t q = f.size; q;) {
      const auto k = std::min<std::uint64_t>(q, buf.size());
      if (!in.read(buf.data(), std::streamsize(k))) { o.close(); std::error_code e; std::filesystem::remove(tmp, e); msg += "no se pudo leer " + f.src + "\n"; return false; }
      o.write(buf.data(), std::streamsize(k)); q -= k;
    }
  }
  o.close();
  std::error_code ec;
  if (!o) { std::filesystem::remove(tmp, ec); msg += "no se pudo escribir " + out + " (disco lleno?)\n"; return false; }
  std::filesystem::rename(tmp, out, ec);
  if (ec) { std::filesystem::remove(out, ec); std::filesystem::rename(tmp, out, ec); }
  msg += out + ": " + std::to_string(files.size()) + " archivos, " + std::to_string(off / (1024 * 1024)) + " MB\n";
  return !ec;
}

inline std::string createPaks(const std::string& exeDir) {
  init(exeDir, true);
  const auto& s = st();
  std::string msg;
  std::error_code ec;
  auto pick = [&](const std::string& name) { if (std::filesystem::exists(s.base + name, ec)) return s.base; for (const auto& d : s.up) if (std::filesystem::exists(d + name, ec)) return d; return std::string(); };
  auto ext = [](const std::string& n) { const auto d = n.rfind('.'); return d == std::string::npos ? std::string() : lower(n.substr(d)); };
  auto uno = [&](std::vector<Pieza>& v, const std::string& name) {
    if (const auto d = pick(name); !d.empty()) v.push_back({name, d + name, 0, std::filesystem::file_size(d + name, ec)});
    else if (const auto it = s.index.find(lower(name)); it != s.index.end()) v.push_back({it->second.name, it->second.pak, it->second.off, it->second.size});
  };
  auto folder = [&](std::vector<Pieza>& v, const std::string& name, auto keep) {
    if (const std::string d = pick(name); !d.empty()) {
      const std::filesystem::path root = d + name; bool hay = false;
      for (auto it = std::filesystem::recursive_directory_iterator(root, ec); !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
        if (!it->is_regular_file(ec)) continue;
        const std::string r = norm(std::filesystem::relative(it->path(), root, ec).generic_string());
        if (!ec && keep(lower(r))) { hay = true; v.push_back({name + "/" + r, it->path().string(), 0, std::filesystem::file_size(it->path(), ec)}); }
      }
      if (hay) return;
    }
    for (const auto& [k, e] : s.index) if (k.rfind(name + "/", 0) == 0 && keep(k.substr(name.size() + 1))) v.push_back({e.name, e.pak, e.off, e.size});
  };
  auto raiz = [](const std::string& r) { return r.find('/') == std::string::npos; };
  std::vector<Pieza> idi, dat;
  for (const char* n : {"textos_es.pak", "textos_ru.pak", "textos_ru_vitco.pak", "voces_es.pak", "voces_es.txt"}) uno(idi, n);
  for (int k = 1; k <= 9; ++k) uno(idi, "videos_es_" + std::to_string(k) + ".pak");
  for (int k = 1; k <= 9; ++k) uno(idi, "voces_ru_" + std::to_string(k) + ".pak");
  folder(dat, "voces_propias", [&](const std::string& r) { return ext(r) == ".wav" && raiz(r); });
  folder(idi, "videos_propios", [&](const std::string& r) { return ext(r) == ".wav" && raiz(r); });
  folder(dat, "armas", [&](const std::string& r) {
    return r.rfind("juegos/", 0) != 0 && r.rfind("reemplazados/", 0) != 0 && r.find("respaldo") == std::string::npos && ext(r) != ".png" && r != "cache_fotos_menu.bin" &&
           r != "informe_armas.txt" && r != "catalogo_armas.txt" && r != "banco_atlas.bin" && r != "banco_tris.txt"; });
  folder(dat, "personajes", [&](const std::string& r) { return r.find("respaldo") == std::string::npos && ext(r) != ".png" && ext(r) != ".md" && (ext(r) != ".pak" || raiz(r)); });
  folder(dat, "sonidos", [&](const std::string& r) { return ext(r) == ".wav"; });
  folder(dat, "videos_propios", [&](const std::string& r) { return ext(r) == ".mpg" && raiz(r); });
  folder(dat, "mj", [&](const std::string&) { return true; });
  folder(dat, "sala_mapas", [&](const std::string& r) { return ext(r) == ".bmp" && raiz(r); });
  if (idi.empty()) msg += "idiomas.pak: no hay archivos de idiomas (textos_es.pak, voces_es.pak...)\n"; else writePak(s.base + "idiomas.pak", idi, msg);
  if (dat.empty()) msg += "data.pak: no hay carpetas armas, personajes, sonidos...\n"; else writePak(s.base + "data.pak", dat, msg);
  return msg;
}

}

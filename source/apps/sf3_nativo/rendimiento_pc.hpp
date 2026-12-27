#pragma once
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#if defined(__x86_64__) || defined(__i386__)
#include <cpuid.h>
#endif
#ifdef _WIN32
#include <windows.h>
#endif

namespace rendimiento_pc {

inline std::string nombreProcesador() {
#if defined(__x86_64__) || defined(__i386__)
    unsigned int r[12]{};
    unsigned int maxExt = __get_cpuid_max(0x80000000u, nullptr);
    if (maxExt >= 0x80000004u) {
        __get_cpuid(0x80000002u, &r[0], &r[1], &r[2], &r[3]);
        __get_cpuid(0x80000003u, &r[4], &r[5], &r[6], &r[7]);
        __get_cpuid(0x80000004u, &r[8], &r[9], &r[10], &r[11]);
        char s[49]{};
        std::memcpy(s, r, 48);
        std::string n = s;
        while (!n.empty() && n.front() == ' ') n.erase(n.begin());
        while (!n.empty() && n.back() == ' ') n.pop_back();
        return n;
    }
#endif
    return "desconocido";
}

#ifdef _WIN32

struct Nucleo { WORD group; BYTE number; BYTE clase; ULONG id; };
inline std::vector<Nucleo>& nucleos() { static std::vector<Nucleo> v; return v; }
inline int& claseMin() { static int c = 0; return c; }
inline int& claseMax() { static int c = 0; return c; }
inline bool hibrido() { return !nucleos().empty() && claseMin() != claseMax(); }

inline void leerNucleos() {
    using GetSysCpuSet = BOOL(WINAPI*)(PVOID, ULONG, PULONG, HANDLE, ULONG);
    auto fn = reinterpret_cast<GetSysCpuSet>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetSystemCpuSetInformation")));
    if (!fn) return;
    ULONG len = 0;
    fn(nullptr, 0, &len, GetCurrentProcess(), 0);
    if (!len) return;
    std::vector<unsigned char> buf(len);
    if (!fn(buf.data(), len, &len, GetCurrentProcess(), 0)) return;

    int cmin = 255, cmax = -1;
    for (ULONG off = 0; off + 8 <= len;) {
        const ULONG size = *reinterpret_cast<const ULONG*>(buf.data() + off);
        const ULONG type = *reinterpret_cast<const ULONG*>(buf.data() + off + 4);
        if (size < 20 || off + size > len) break;
        if (type == 0) {
            const unsigned char* p = buf.data() + off + 8;
            Nucleo n{};
            n.id = *reinterpret_cast<const ULONG*>(p);
            n.group = *reinterpret_cast<const WORD*>(p + 4);
            n.number = p[6];
            n.clase = p[10];
            nucleos().push_back(n);
            cmin = std::min<int>(cmin, n.clase);
            cmax = std::max<int>(cmax, n.clase);
        }
        off += size;
    }
    if (!nucleos().empty()) { claseMin() = cmin; claseMax() = cmax; }
}

inline int claseActual() {
    if (nucleos().empty()) return -1;
    PROCESSOR_NUMBER pn{};
    GetCurrentProcessorNumberEx(&pn);
    for (const auto& n : nucleos())
        if (n.group == pn.Group && n.number == pn.Number) return n.clase;
    return -1;
}

inline void quitarFrenoProceso() {

    struct Estado { ULONG version, control, state; } e{1u, 0x1u | 0x4u, 0u};
    using SetProcInfo = BOOL(WINAPI*)(HANDLE, int, LPVOID, DWORD);
    if (auto fn = reinterpret_cast<SetProcInfo>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("kernel32.dll"), "SetProcessInformation"))))
        fn(GetCurrentProcess(), 4, &e, sizeof e);
}

inline void quitarFrenoHilo() {

    struct Estado { ULONG version, control, state; } e{1u, 0x1u, 0u};
    using SetThrInfo = BOOL(WINAPI*)(HANDLE, int, LPVOID, DWORD);
    if (auto fn = reinterpret_cast<SetThrInfo>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("kernel32.dll"), "SetThreadInformation"))))
        fn(GetCurrentThread(), 3, &e, sizeof e);
}

inline int soloNucleosRendimiento() {
    if (!hibrido()) return 0;
    std::vector<ULONG> ids;
    for (const auto& n : nucleos()) if (n.clase == claseMax()) ids.push_back(n.id);
    using SetSel = BOOL(WINAPI*)(HANDLE, const ULONG*, ULONG);
    auto fn = reinterpret_cast<SetSel>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("kernel32.dll"), "SetThreadSelectedCpuSets")));
    if (!fn || ids.empty() || !fn(GetCurrentThread(), ids.data(), ULONG(ids.size()))) return 0;
    return int(ids.size());
}

inline std::string energia() {
    SYSTEM_POWER_STATUS s{};
    if (!GetSystemPowerStatus(&s)) return "?";
    std::string r = s.ACLineStatus == 1 ? "enchufado" : s.ACLineStatus == 0 ? "bateria" : "?";
    if (s.BatteryLifePercent <= 100) r += " " + std::to_string(int(s.BatteryLifePercent)) + "%";
    if (s.SystemStatusFlag & 1) r += " (ahorro de bateria)";
    return r;
}
#endif

inline void procesoRendimiento(std::FILE* log) {
    const std::string cpu = nombreProcesador();
#ifdef _WIN32
    leerNucleos();
    quitarFrenoProceso();
    SetPriorityClass(GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS);
    int p = 0, e = 0;
    for (const auto& n : nucleos()) (n.clase == claseMax() ? p : e)++;
    if (log) std::fprintf(log, "procesador: %s; %d hilos logicos%s; %s\n", cpu.c_str(), int(nucleos().size()),
                          hibrido() ? (", " + std::to_string(p) + " de rendimiento (P) y " + std::to_string(e) + " de eficiencia (E)").c_str() : ", todos iguales",
                          energia().c_str());
#else
    if (log) std::fprintf(log, "procesador: %s\n", cpu.c_str());
#endif
}

inline void hiloEmulacion(std::FILE* log, bool soloP) {
#ifdef _WIN32
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    quitarFrenoHilo();
    const int n = soloP ? soloNucleosRendimiento() : 0;
    if (log && hibrido()) std::fprintf(log, "emulacion: %s\n", n ? ("solo en los " + std::to_string(n) + " hilos de nucleos P (nucleos_rendimiento=0 para quitarlo)").c_str() : "en cualquier nucleo (nucleos_rendimiento=0)");
#else
    (void)log; (void)soloP;
#endif
}

inline void hiloDibujo() {
#ifdef _WIN32
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    quitarFrenoHilo();
#endif
}

}

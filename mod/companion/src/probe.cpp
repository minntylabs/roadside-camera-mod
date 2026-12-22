// Probe: can this program open the game and read its memory? Prints the
// showing replay camera's position and aim from the static view ray.
// Optional argument: also write the result to this file (some launchers
// give a Windows program no visible console).
#include "carfind.h"
#include <cstring>
#include <cstdlib>
#include <cstdio>

static const uint64_t VIEW_RAY = 0x14d8202b0;   // f32 pos xyz, then unit aim xyz

int main(int argc, char** argv) {
    if (argc > 1) std::freopen(argv[1], "w", stdout);
    GameProcess g;
    if (!g.open()) {
        std::printf("game not found or access refused (pid %lu, error %lu)\n",
                    g.pid(), GetLastError());
        return 1;
    }
    float v[6];
    if (!g.read(VIEW_RAY, v, sizeof v)) {
        std::printf("opened pid %lu but read failed (error %lu)\n", g.pid(), GetLastError());
        return 2;
    }
    if (argc > 5 && std::strcmp(argv[2], "writetest") == 0) {   // probe OUT writetest ADDR COUNT HZ
        // Writes the double at ADDR back unchanged COUNT times at HZ: measures
        // whether writes under Wine disturb the game, without changing data.
        uint64_t a = std::strtoull(argv[3], nullptr, 0);
        int count = std::atoi(argv[4]), hz = std::atoi(argv[5]);
        double v;
        int ok = 0;
        DWORD t0 = GetTickCount();
        for (int i = 0; i < count; ++i) {
            if (g.get(a, v) && g.put(a, v)) ++ok;
            if (hz > 0) Sleep(1000 / hz);
        }
        std::printf("writetest %d/%d ok in %lu ms\n", ok, count, GetTickCount() - t0);
    }
    if (argc > 2 && std::strcmp(argv[2], "scan") == 0) {     // probe OUT scan
        DWORD t0 = GetTickCount();
        auto hits = scan_f64(g, {-2124.8203125, 148.7109375, -2953.1171875}, 1e-3);
        std::printf("%zu copies (%lu ms)", hits.size(), GetTickCount() - t0);
        for (size_t i = 0; i < hits.size() && i < 5; ++i) std::printf(" %#llx", (unsigned long long)hits[i]);
        std::printf("\n");
    }
    if (argc > 2 && std::strcmp(argv[2], "findcam") == 0) {   // probe OUT findcam
        LiveCamera cam(g);
        DWORD t0 = GetTickCount();
        bool ok = cam.find({-2124.8203125, 148.7109375, -2953.1171875});   // Roadside marker
        std::printf("live camera %s %#llx (%lu ms)\n", ok ? "found" : "NOT found",
                    (unsigned long long)cam.addr(), GetTickCount() - t0);
    }
    if (argc > 2 && std::strcmp(argv[2], "findcar") == 0) {   // probe OUT findcar (replay playing)
        LiveCamera cam(g);
        if (!cam.find({-2124.8203125, 148.7109375, -2953.1171875})) {
            std::printf("live camera NOT found (Roadside type showing?)\n");
        } else {
            DWORD t0 = GetTickCount();
            CarFinder cf(cam);
            auto copies = cf.find();
            Vec3 c{};
            bool ok = cf.position(copies, c);
            std::printf("car: %zu copies (%lu ms)", copies.size(), GetTickCount() - t0);
            if (ok) std::printf(" at %.1f %.1f %.1f", c.x, c.y, c.z);
            std::printf("\n");
        }
    }
    std::printf("pid %lu camera pos %.2f %.2f %.2f aim %.3f %.3f %.3f\n",
                g.pid(), v[0], v[1], v[2], v[3], v[4], v[5]);
    return 0;
}

#include "memscan.h"
#include <algorithm>
#include <cmath>

// Not the memory shared with the graphics card (write-combined, uncached):
// on Windows the game has over 8 GB of it, some of it read at 50 MB/s (normal
// memory: 10 GB/s and more), and the camera is never in there.
static bool writable(const MEMORY_BASIC_INFORMATION& m) {
    if (m.State != MEM_COMMIT || (m.Protect & (PAGE_GUARD | PAGE_NOACCESS | PAGE_WRITECOMBINE | PAGE_NOCACHE)))
        return false;
    DWORD p = m.Protect & 0xff;
    return p == PAGE_READWRITE || p == PAGE_WRITECOPY || p == PAGE_EXECUTE_READWRITE;
}

// Bytes per read. Under Wine one server process answers all programs in turn,
// so the game waits while it copies: up to 15 ms for 64 MB, 0.3 ms for 1 MB
// (which is also the faster way to read it all).
static const uint64_t CHUNK = 1u << 20;

bool MemScanner::next(uint64_t bytes, const ChunkFn& f, size_t overlap, uint64_t limit) {
    const uint64_t MAX_REGION = uint64_t(1) << 31;
    MEMORY_BASIC_INFORMATION m;
    while (at_ < limit && VirtualQueryEx(g_.handle(), reinterpret_cast<LPCVOID>(at_), &m, sizeof m) == sizeof m) {
        const uint64_t end = reinterpret_cast<uint64_t>(m.BaseAddress) + m.RegionSize;
        if (end <= at_) return false;
        if (!writable(m) || m.RegionSize > MAX_REGION) {
            at_ = end;
            continue;
        }
        while (at_ < end && at_ < limit) {
            if (bytes == 0) return true;
            const uint64_t a = at_, step = std::min({CHUNK, end - a, bytes});
            const size_t n = size_t(std::min<uint64_t>(step + overlap * 8, end - a)) / 8;
            if (buf_.size() < n) buf_.resize(n);
            SIZE_T got = 0;
            ReadProcessMemory(g_.handle(), reinterpret_cast<LPCVOID>(a), buf_.data(), n * 8, &got);
            at_ += step, bytes -= step;
            if (got >= 24 && !f(a, buf_.data(), got / 8)) return false;
        }
    }
    return false;
}

void for_each_chunk(const GameProcess& g, const ChunkFn& f, size_t overlap) {
    MemScanner(g).next(MemScanner::NO_LIMIT, f, overlap);
}

static bool close_to(double a, double b, double r) { return std::fabs(a - b) < r; }

std::vector<uint64_t> scan_f64(const GameProcess& g, const Vec3& p, double radius) {
    std::vector<uint64_t> hits;
    for_each_chunk(g, [&](uint64_t a, const double* v, size_t n) {
        for (size_t i = 0; i + 2 < n; ++i)
            if (close_to(v[i], p.x, radius) && close_to(v[i + 1], p.y, radius) &&
                close_to(v[i + 2], p.z, radius))
                hits.push_back(a + i * 8);
        return true;
    });
    return hits;
}

std::vector<uint64_t> scan_f64_box(const GameProcess& g, const Vec3& lo, const Vec3& hi) {
    std::vector<uint64_t> hits;
    auto in = [](double v, double a, double b) { return v >= a && v <= b; };
    for_each_chunk(g, [&](uint64_t a, const double* v, size_t n) {
        for (size_t i = 0; i + 2 < n; ++i)
            if (in(v[i], lo.x, hi.x) && in(v[i + 1], lo.y, hi.y) && in(v[i + 2], lo.z, hi.z))
                hits.push_back(a + i * 8);
        return true;
    });
    return hits;
}

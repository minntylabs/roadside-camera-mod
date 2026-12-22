// Search the game's writable memory for float64 x, y, z positions.
#pragma once
#include "gameproc.h"
#include <functional>
#include <vector>

struct Vec3 { double x, y, z; };

// Calls `f(addr, values, count)` for each chunk of committed writable
// memory, read as float64, until it returns false. Chunks overlap by
// `overlap` values (2: no triple is cut).
using ChunkFn = std::function<bool(uint64_t addr, const double* v, size_t n)>;
void for_each_chunk(const GameProcess& g, const ChunkFn& f, size_t overlap = 2);

// The same in parts, for searches that must not hold up the caller: each
// next() reads up to `bytes` more, below address `limit`.
class MemScanner {
public:
    static constexpr uint64_t NO_LIMIT = ~uint64_t(0);
    explicit MemScanner(const GameProcess& g) : g_(g) {}
    // False once there is nothing more, or `f` returned false.
    bool next(uint64_t bytes, const ChunkFn& f, size_t overlap = 2, uint64_t limit = NO_LIMIT);
    void restart(uint64_t from = START) { at_ = from; }

private:
    static constexpr uint64_t START = 0x10000;
    const GameProcess& g_;
    uint64_t at_ = START;
    std::vector<double> buf_;
};

// Addresses (8-byte aligned) of every float64 triple within `radius` of
// `p` on each axis, in committed writable memory.
std::vector<uint64_t> scan_f64(const GameProcess& g, const Vec3& p, double radius);
// The same for every triple inside the box `lo`..`hi` (each axis).
std::vector<uint64_t> scan_f64_box(const GameProcess& g, const Vec3& lo, const Vec3& hi);

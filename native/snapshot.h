#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <tuple>

namespace worst_map {
enum class Visit { busy, session_mismatch, visited };
using Guid = std::array<uint8_t, 16>;
using Position = std::array<double, 3>;
constexpr unsigned capacity = 4096;

struct Row {
    Guid id{}, type{};
    Position position{};
    uint32_t type_hash{};
    uint8_t visibility{};
    bool dungeon{};
};

inline uint32_t hash(const Guid& guid) {
    uint32_t value = 2166136261u;
    for (auto byte : guid) value = (value ^ byte) * 16777619u;
    return value;
}

// Raw GUID bytes from this client's MapMarker-bearing templates.
constexpr Guid obelisk{0xe1,0x90,0x31,0x64,0xcf,0xb5,0xa2,0x44,0x80,0x01,0x75,0x08,0xea,0x87,0x78,0x47};
constexpr Guid shrine{0xce,0xf2,0x86,0xd4,0xa3,0x66,0xf4,0x4e,0x86,0xa4,0xbf,0x2e,0xa9,0xa2,0x43,0x73};

constexpr Guid farm{0xda,0xb5,0x92,0xfa,0x59,0x65,0xd5,0x45,0xa7,0xc0,0x66,0xe3,0xb5,0xd5,0xa9,0x0a};
constexpr Guid mine{0x98,0x99,0xdc,0x9b,0xa4,0xa8,0xde,0x4e,0x97,0x9d,0x9a,0x81,0x5e,0x10,0x6d,0xf0};
constexpr Guid verdant_pasture{0x10,0x83,0xae,0x4a,0x18,0xc0,0x75,0x4d,0xb5,0x13,0x17,0xee,0xde,0x60,0x4e,0xfc};
constexpr Guid goat_farm{0x63,0x23,0x9d,0x75,0xea,0x40,0xb8,0x4d,0x90,0x0d,0xd0,0x95,0x48,0xa9,0x38,0x29};
constexpr Guid sunsimmer{0x74,0x12,0x38,0xe4,0xbd,0x3b,0xb2,0x49,0x9c,0xb1,0x8b,0x0a,0x7d,0xb6,0x7a,0x82};
constexpr Guid quarry{0x5a,0xe8,0xb9,0x1e,0x6f,0x20,0x82,0x4f,0xaa,0x22,0xf3,0x52,0xa8,0x05,0xc5,0x6f};
constexpr Guid wetlands_mine{0xc6,0xaf,0x99,0x67,0x65,0x11,0xe1,0x4c,0xa2,0x82,0x0f,0xe5,0x38,0xa3,0xce,0xec};

enum class Kind { unsupported, obelisk, shrine, farm, mine };
inline Kind marker_kind(const Row& r) {
    if (r.type == obelisk) return Kind::obelisk;
    if (r.type == shrine) return Kind::shrine;
    if (r.type == farm && (r.id == verdant_pasture || r.id == goat_farm || r.id == sunsimmer)) return Kind::farm;
    if (r.type == mine && (r.id == quarry || r.id == wetlands_mine)) return Kind::mine;
    return Kind::unsupported;
}

inline bool rumor(uint32_t type) {
    return type == 0xafce0c5fu || type == 0x8ba7c122u ||
           type == 0xc52e92e5u || type == 0xa7cadc08u;
}

inline bool valid(const Row& row) {
    const auto& p = row.position;
    return !row.dungeon && row.id != Guid{} && p[0] >= 0 && p[0] <= 12000 &&
           p[1] >= -1000 && p[1] <= 5000 && p[2] >= 0 && p[2] <= 12000;
}

struct Marker { Position position; Kind kind; };

struct Stats {
    unsigned rows{}, candidates{}, unsupported{}, invalid{}, vanilla{}, duplicates{}, shown{};
    uint32_t example_type{};
    unsigned rejection{}, farms{}, mines{};
};

// Pre opens one batch. Each Before owns a disjoint reservation until its
// callback returns. Kiln joins all client jobs before Post calls publish.
class Snapshots {
    std::array<Row, capacity> staging{};
    std::atomic<unsigned> used{};
    std::atomic<unsigned> failure{};
    std::mutex publication;
    std::array<Marker, capacity> ready{};
    unsigned count{};
    uint64_t session{};
public:
    void invalidate(uint64_t new_session) {
        std::lock_guard lock(publication);
        session = new_session;
        count = 0;
    }
    void begin() {
        used = 0;
        failure = 0;
    }
    enum Rejection : unsigned { limit = 1, slot_or_iterator = 2, row_count = 4, slice_context = 8 };
    void reject(Rejection reason) { failure.fetch_or(reason); }
    Row* reserve(unsigned n) {
        if (failure) return nullptr;
        if (n > capacity) { reject(limit); return nullptr; }
        unsigned offset = used.fetch_add(n);
        if (offset > capacity - n) { reject(limit); return nullptr; }
        return staging.data() + offset;
    }
    Stats publish(uint64_t generation, uint64_t expected_rows) {
        Stats stats{};
        stats.rows = used.load();
        stats.rejection = failure.load();
        if (stats.rows > capacity) stats.rejection |= limit;
        if (stats.rows != expected_rows) stats.rejection |= row_count;
        unsigned n = stats.rejection ? 0 : stats.rows;
        // Remove invalid positions before floating-point ordering.
        auto end = std::remove_if(staging.begin(), staging.begin() + n, [&](const Row& row) {
            if (valid(row)) return false;
            ++stats.invalid;
            return true;
        });
        std::sort(staging.begin(), end, [](const Row& a, const Row& b) {
            return std::tie(a.id, a.position, a.type, a.visibility) <
                   std::tie(b.id, b.position, b.type, b.visibility);
        });
        // Compact in place. The write index never overtakes the current group.
        for (auto group = staging.begin(); group != end;) {
            auto next = std::find_if(group, end, [&](const Row& r) { return r.id != group->id || r.position != group->position; });
            bool has_rumor = std::any_of(group, next, [](const Row& r) {
                return r.visibility && rumor(r.type_hash);
            });
            for (auto it = group; it != next;) {
                auto last = std::find_if(it, next, [&](const Row& r) {
                    return r.type != it->type;
                });
                unsigned hidden = unsigned(std::find_if(it, last, [](const Row& r) {
                    return r.visibility != 0;
                }) - it);
                if (marker_kind(*it) == Kind::unsupported) {
                    stats.unsupported += hidden;
                    if (hidden && !stats.example_type) stats.example_type = it->type_hash;
                } else {
                    stats.candidates += hidden;
                    if (hidden && (has_rumor || it + hidden != last)) stats.duplicates += hidden;
                    else if (hidden) {
                        stats.duplicates += hidden - 1;
                        if (it->type == farm) ++stats.farms;
                        if (it->type == mine) ++stats.mines;
                        staging[stats.shown++] = *it;
                    }
                }
                stats.vanilla += unsigned(last - it) - hidden;
                it = last;
            }
            group = next;
        }
        std::lock_guard lock(publication);
        if (session && session == generation) {
            count = stats.shown;
            for (unsigned i = 0; i < count; ++i) ready[i] = {staging[i].position, marker_kind(staging[i])};
        }
        return stats;
    }
    template<class Draw>
    Visit visit(uint64_t generation, Draw draw) {
        std::unique_lock lock(publication, std::try_to_lock);
        if (!lock) return Visit::busy;
        if (!generation || session != generation) return Visit::session_mismatch;
        draw(ready.data(), count);
        return Visit::visited;
    }
};
}

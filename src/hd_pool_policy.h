// Pure scheduling policy shared with the offline stress test.
#pragma once
#include <cstdint>
#include <cstddef>
namespace hd_pool_policy {
constexpr size_t kSlots = 192; // (96 ran full on the World Map: the desk, roads and ground together)
constexpr uint32_t kPixels = 256, kBytes = kPixels * kPixels * 4;
constexpr uint32_t kUploadsPerFrame = 4;
struct Slot {
    uint64_t key{}, pending{}, lastUse{}, readyFrame{};
    bool valid{}, queued{};
};
inline bool Retired(const Slot& s, uint64_t frame, uint64_t completed) {
    return !s.queued && frame && (!s.valid || (s.lastUse && s.lastUse < frame && s.lastUse <= completed));
}
inline int Find(const Slot* slots, uint64_t key) {
    for (size_t i=0;i<kSlots;++i)
        if ((slots[i].valid && slots[i].key==key) || (slots[i].queued && slots[i].pending==key)) return int(i);
    return -1;
}
inline int Victim(const Slot* slots, uint64_t frame, uint64_t completed) {
    int best=-1;
    for (size_t i=0;i<kSlots;++i) if(Retired(slots[i],frame,completed)) {
        if(!slots[i].valid)return int(i);
        if(best<0 || slots[i].lastUse<slots[best].lastUse)best=int(i);
    }
    return best;
}
}

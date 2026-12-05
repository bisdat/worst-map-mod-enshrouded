#include "../src/hd_pool_policy.h"
#include <array>
#include <cassert>
#include <cstdio>
using namespace hd_pool_policy;
int main() {
    std::array<Slot, kSlots> slots{};
    assert(Victim(slots.data(), 0, 0) == -1);
    for (size_t i = 0; i < kSlots; ++i) {
        const int index = Victim(slots.data(), 100, 0);
        assert(index == int(i));
        slots[i] = {0, i + 1, 0, 0, false, true};
        assert(Find(slots.data(), i + 1) == index);
    }
    assert(Victim(slots.data(), 100000, 100000) == -1);
    for (auto& slot : slots) slot = {1, 0, 100, 84, true, false};
    assert(Victim(slots.data(), 2000, 99) == -1); // stalled GPU
    assert(Victim(slots.data(), 100, 100) == -1); // same frame, even when reported complete
    assert(Victim(slots.data(), 101, 100) == 0);
    slots[0].lastUse = 101;
    assert(Victim(slots.data(), 102, 100) == 1);
    slots = {};
    size_t reuses = 0;
    for (uint64_t next = 10; next < 10010; ++next) {
        for (unsigned j = 0; j < kUploadsPerFrame; ++j) {
            const auto key = next * kUploadsPerFrame + j;
            const auto i = Victim(slots.data(), next, next - 8);
            assert(i >= 0);
            reuses += slots[i].valid;
            slots[i] = {key, 0, next, next, true, false};
            assert(Find(slots.data(), key) == i);
        }
    }
    assert(reuses == 40000 - kSlots);
    std::puts("PASS: completed-frame reuse, stalled GPU, same-frame exclusion and bounded pool");
}

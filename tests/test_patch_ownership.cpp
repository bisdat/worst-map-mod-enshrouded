// Specification fixture for future publication at a proved exclusive safe point.
// Storage is private data. No game memory or protection APIs are used here.
#include "../src/patches.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <vector>

using namespace unlock_map_markers;
using Bytes = std::vector<uint8_t>;

struct Receipt {
    Bytes before, after;
    bool held = false;
};

struct Fixture {
    std::array<Receipt, kNumPatchSites> receipts;
    std::array<Bytes, kNumPatchSites> memory;
    bool ready = false;

    Fixture() {
        for (size_t i = 0; i < receipts.size(); ++i) {
            auto& r = receipts[i];
            const auto& site = kPatchSites[i];
            r.before.assign(site.originalBytes, site.originalBytes + site.patchSize);
            r.after.assign(site.replacementBytes, site.replacementBytes + site.patchSize);
            memory[i] = r.before;
        }
    }

    bool Retire() {
        ready = false;
        bool restored = true;
        for (size_t i = receipts.size(); i-- > 0;) {
            auto& r = receipts[i];
            if (!r.held) continue;
            if (memory[i] == r.after) memory[i] = r.before;
            else restored = false;
            r.held = false;
        }
        return restored;
    }

    // Failure boundaries include the point after the last successful write.
    bool Publish(size_t failAfter) {
        for (size_t i = 0; i < receipts.size(); ++i) {
            auto& r = receipts[i];
            if (i == failAfter || memory[i] != r.before) {
                Retire();
                return false;
            }
            memory[i] = r.after;
            r.held = true;
        }
        if (receipts.size() == failAfter) {
            Retire();
            return false;
        }
        ready = true;
        return true;
    }
};

int main() {
    for (size_t fail = 0; fail <= kNumPatchSites; ++fail) {
        Fixture f;
        const auto original = f.memory;
        assert(!f.Publish(fail) && !f.ready && f.memory == original);
    }
    for (size_t conflict = 0; conflict < kNumPatchSites; ++conflict) {
        Fixture f;
        f.memory[conflict] = f.receipts[conflict].after; // another writer got here first
        const auto initial = f.memory;
        assert(!f.Publish(kNumPatchSites + 1) && !f.ready && f.memory == initial);
        Fixture changed;
        auto expected = changed.memory;
        assert(changed.Publish(kNumPatchSites + 1) && changed.ready);
        changed.memory[conflict][0] ^= 1;
        expected[conflict] = changed.memory[conflict];
        assert(!changed.Retire() && !changed.ready && changed.memory == expected);
    }
    Fixture f;
    const auto initial = f.memory;
    assert(f.Publish(kNumPatchSites + 1) && f.ready);
    for (size_t i = 0; i < kNumPatchSites; ++i) assert(f.memory[i] == f.receipts[i].after);
    assert(f.Retire() && f.memory == initial && !f.ready);
    std::puts("PASS: four-site data transaction, five injected failure boundaries, eight ownership conflicts and clean retirement");
}

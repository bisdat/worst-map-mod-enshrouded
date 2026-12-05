#pragma once
#include "patches.h"
#include <array>

namespace unlock_map_markers {
// Private to a generation. The caller must exclude concurrent execution and
// modification at all four sites for the entire operation, including rollback.
class MarkerTransaction {
    std::array<bool, kNumPatchSites> owned_{};
public:
    bool Owns(size_t i) const { return owned_[i]; }
    // Used only after the native batch has restored this site's byte snapshot.
    void RestoreReceipt(size_t i, bool owned) { owned_[i] = owned; }

    template<class Memory>
    bool Retire(Memory& memory) {
        bool ok = true;
        for (size_t i = kNumPatchSites; i-- > 0;) {
            if (!owned_[i]) continue;
            const auto& site = kPatchSites[i];
            if (!memory.Matches(i, site.replacementBytes)) {
                // Ownership was lost. Never overwrite the new occupant.
                owned_[i] = false;
                ok = false;
            } else if (memory.Write(i, site.originalBytes)) {
                owned_[i] = false;
            } else {
                ok = false; // retain the receipt so retirement can be retried
            }
        }
        return ok;
    }

    template<class Memory>
    bool Install(Memory& memory) {
        // Validate even previously owned sites before making any new edit.
        for (size_t i = 0; i < kNumPatchSites; ++i) {
            const auto& site = kPatchSites[i];
            if (!memory.Matches(i, owned_[i] ? site.replacementBytes : site.originalBytes))
                return false;
        }
        std::array<bool, kNumPatchSites> added{};
        for (size_t i = 0; i < kNumPatchSites; ++i) {
            if (owned_[i]) continue;
            if (!memory.Write(i, kPatchSites[i].replacementBytes)) {
                for (size_t j = i; j-- > 0;) {
                    if (added[j] && memory.Matches(j, kPatchSites[j].replacementBytes) &&
                        memory.Write(j, kPatchSites[j].originalBytes))
                        owned_[j] = false;
                }
                return false;
            }
            added[i] = owned_[i] = true;
        }
        return true;
    }
};
}

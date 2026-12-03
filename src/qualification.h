#pragma once

#include "catalogue_textures.h"
#include "patches.h"
#include <string>

namespace qualification {
inline constexpr char executableHash[] = "12360f808cd3116e4169269e7f8ffd012cdb37ed38956c8dbfebf3bc0bb4bc33";
inline constexpr char greeneyeHash[] = "6e4472cb72b8675c8e44ca57b116cd84fdd595e9cc8c861b5ceb43f161277439";
inline constexpr char kilnCoreHash[] = "a2cb35057a16ab4b7fe31eb41409595a9eda4dc83a0c2963dc268348000b700c";
inline constexpr uint32_t timestamp = 0x6b10442d;
inline constexpr uint32_t imageSize = 0x2a7b000;
inline constexpr uint32_t markerRvas[] = {0x31989d, 0x319ec9, 0xd4bbe5, 0xd4bbd2};
struct Asset { const char* file; const char* sha256; };
inline constexpr Asset geography[] = {
    {"roads.bin", "b0980dac2409f46c9ea1cf2b75b94f8c089a566a2659dcafa08696ef747a48f3"},
    {"water.bin", "9394e987d9c8d69336117caafe232cf7271d101b70ec29b0dff6202cd2fcd030"},
    {"ground.bin", "c8bb100f71b3dab767994840d411d6c204557c2f519566eb5502ac14a699df2e"}
};

inline bool StockMarkerSites(uint8_t* text, size_t size, uintptr_t imageBase) {
    using namespace unlock_map_markers;
    for (size_t i = 0; i < kNumPatchSites; ++i) {
        const auto& spec = kPatchSites[i];
        const auto hit = FindPatchSite(text, size, spec);
        if (hit.matchCount != 1 || hit.state != SiteMatchState::Unpatched ||
            reinterpret_cast<uintptr_t>(hit.patchAddress) - imageBase != markerRvas[i] ||
            std::memcmp(hit.patchAddress, spec.originalBytes, spec.patchSize) != 0) return false;
    }
    return true;
}

// No publication callback: Kiln can still decline the generation after GreeneyeModStart returns.
// Direct writes and GPU setup cannot participate in that commit under the current implementation.
template<class Checks>
const char* Inspect(Checks& checks) {
    if (!checks.Host()) return "Unsupported Kiln compatibility host";
    if (!checks.Executable()) return "Unsupported executable fingerprint or PE metadata";
    if (!checks.Geography()) return "Missing or changed geographical data";
    if (!checks.Textures()) return "Unreadable active UI texture catalogue";
    if (!checks.Markers()) return "Marker sites differ from the reviewed stock client";
    if (!checks.Bindings()) return "Required map or tile bindings failed preflight";
    return "Offline target recognised. Activation withheld: menuHeader UI lifetime, GPU lifecycle and publication unqualified";
}
} // namespace qualification

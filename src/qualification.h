#pragma once

#include "catalogue_textures.h"
#include "patches.h"
#include "client_27093864.h"
#include <string>

namespace qualification {
inline constexpr char executableHash[] = "12360f808cd3116e4169269e7f8ffd012cdb37ed38956c8dbfebf3bc0bb4bc33";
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

template<class Host>
bool BindingMatches(const Host& host, uint8_t* base, const Binding& binding) {
    if (host.find(binding.signature, nullptr) != base + binding.anchor) return false;
    if (!binding.length) return true;
    uint8_t original[sizeof(binding.original)]{};
    if (binding.length > sizeof(original)) return false;
    host.read(base + binding.entry, original, binding.length);
    return std::memcmp(original, binding.original, binding.length) == 0;
}

// GreeneyeModStart runs before host acceptance. These checks grant no write ownership.
template<class Checks>
const char* TargetFailure(Checks& checks) {
    if (auto error = checks.HostFailure()) return error;
    if (!checks.Executable()) return "Unsupported executable fingerprint or PE metadata";
    if (!checks.Geography()) return "Missing or changed geographical data";
    if (!checks.Textures()) return "Unreadable active UI texture catalogue";
    if (!checks.Markers()) return "Marker sites differ from the reviewed stock client";
    if (!checks.Bindings()) return "Required map or tile bindings failed preflight";
    return checks.RenderFailure();
}
template<class Checks>
const char* Inspect(Checks& checks) {
    if (const auto* failure = TargetFailure(checks)) return failure;
    return "Offline target recognised. Activation withheld: menuHeader UI lifetime, GPU lifecycle and publication unqualified";
}
} // namespace qualification

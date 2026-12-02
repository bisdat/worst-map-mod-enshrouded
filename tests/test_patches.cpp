#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <vector>

#include "../src/patches.h"

namespace {

bool TestExecutable(const char* exePath) {
    std::ifstream file(exePath, std::ios::binary | std::ios::ate);
    if (!file) {
        std::fprintf(stderr, "FAIL: Could not open %s\n", exePath);
        return false;
    }

    const std::streamsize size = file.tellg();
    file.seekg(0, std::ios::beg);
    std::vector<uint8_t> buffer(static_cast<size_t>(size));
    if (!file.read(reinterpret_cast<char*>(buffer.data()), size)) {
        std::fprintf(stderr, "FAIL: Could not read %s\n", exePath);
        return false;
    }

    std::printf("Loaded %s (%zu bytes)\n", exePath, buffer.size());

    bool passed = true;
    for (size_t i = 0; i < unlock_map_markers::kNumPatchSites; ++i) {
        const auto& spec = unlock_map_markers::kPatchSites[i];
        auto site = unlock_map_markers::FindPatchSite(buffer.data(), buffer.size(), spec);
        if (site.matchCount != 1 || site.state != unlock_map_markers::SiteMatchState::Unpatched) {
            std::fprintf(
                stderr,
                "FAIL: Site %zu (%s) matchCount=%zu state=%d\n",
                i + 1,
                spec.name,
                site.matchCount,
                static_cast<int>(site.state)
            );
            passed = false;
            continue;
        }
        if (std::memcmp(site.patchAddress, spec.originalBytes, spec.patchSize) != 0) {
            std::fprintf(stderr, "FAIL: Site %zu (%s) did not contain original bytes\n", i + 1, spec.name);
            passed = false;
            continue;
        }
        const size_t fileOffset = static_cast<size_t>(site.patchAddress - buffer.data());

        std::memcpy(site.patchAddress, spec.replacementBytes, spec.patchSize);
        auto patchedSite = unlock_map_markers::FindPatchSite(buffer.data(), buffer.size(), spec);
        std::memcpy(site.patchAddress, spec.originalBytes, spec.patchSize);
        if (patchedSite.matchCount != 1 ||
            patchedSite.state != unlock_map_markers::SiteMatchState::AlreadyPatched ||
            patchedSite.patchAddress != site.patchAddress) {
            std::fprintf(stderr, "FAIL: Site %zu (%s) did not match as AlreadyPatched after patching\n", i + 1, spec.name);
            passed = false;
            continue;
        }

        auto restoredSite = unlock_map_markers::FindPatchSite(buffer.data(), buffer.size(), spec);
        if (restoredSite.matchCount != 1 ||
            restoredSite.state != unlock_map_markers::SiteMatchState::Unpatched ||
            restoredSite.patchAddress != site.patchAddress) {
            std::fprintf(stderr, "FAIL: Site %zu (%s) did not match as Unpatched after restore\n", i + 1, spec.name);
            passed = false;
            continue;
        }
        std::printf("  PASS: Site %zu (%s) unique original at file offset 0x%zx, apply/restore round trip passed\n",
                    i + 1, spec.name, fileOffset);
    }
    return passed;
}

} // namespace

int main(int argc, char** argv) {
    if (argc > 1) {
        bool passed = true;
        for (int i = 1; i < argc; ++i) {
            if (!TestExecutable(argv[i])) passed = false;
        }
        return passed ? 0 : 1;
    }
    if (!TestExecutable("C:\\temp\\enshrouded-re\\bin\\enshrouded.exe")) {
        return 1;
    }
    if (!TestExecutable("C:\\Program Files (x86)\\Steam\\steamapps\\common\\Enshrouded\\enshrouded.exe")) {
        return 1;
    }
    std::printf("ALL %zu PATCH TESTS PASSED ON BOTH EXECUTABLES.\n", unlock_map_markers::kNumPatchSites);
    return 0;
}

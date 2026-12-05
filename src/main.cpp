#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")

#include "qualification.h"
#include "kiln_frame_clock.h"
#ifdef UMM_TEARDOWN_EXPERIMENT
#include "teardown_trace.h"
#endif
#include "client_27093864.h"
#include "ore_deposits.h"
#include "map_natives_table.h"
#include "greeneye.h"
#include "map_key_panel.h"
#include "scan.h"

namespace {
bool MatchesSha256(const std::filesystem::path& path, const char* expected) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    const auto length = file.tellg();
    if (length <= 0 || length > (128 << 20)) return false;
    std::vector<UCHAR> bytes(static_cast<size_t>(length));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(bytes.data()), length)) return false;
    UCHAR digest[32];
    if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, bytes.data(),
                   static_cast<ULONG>(bytes.size()), digest, sizeof(digest)) < 0) return false;
    char hex[65]{};
    for (size_t i = 0; i < sizeof(digest); ++i) std::snprintf(hex + i * 2, 3, "%02x", digest[i]);
    return std::strcmp(hex, expected) == 0;
}

struct ClientChecks {
    std::filesystem::path exe, mod;
    uint8_t* base;
    const GreeneyeHost& host;
    kiln_frames::Clock clock{};

    bool Host() const {
        // API 2 has no version-string service. Identify the loaded release by the actual module paths.
        auto matches = [](HMODULE module, const char* digest) {
            wchar_t path[32768];
            if (!module) return false;
            auto n = GetModuleFileNameW(module, path, static_cast<DWORD>(std::size(path)));
            return n && n < std::size(path) && MatchesSha256(path, digest);
        };
        HMODULE provider = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCWSTR>(host.find), &provider)) return false;
        return host.apiVersion == 2 && matches(provider, qualification::greeneyeHash) &&
            matches(GetModuleHandleW(L"kiln-core.dll"), qualification::kilnCoreHash);
    }
    bool RenderInterface() {
        clock = kiln_frames::FromHost(host);
        return clock.owner && clock.render;
    }
    bool RenderProvider() const {
        HMODULE provider{};
        wchar_t path[32768];
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCWSTR>(clock.render->gpu_frames), &provider)) return false;
        const auto length = GetModuleFileNameW(provider, path, static_cast<DWORD>(std::size(path)));
        return length && length < std::size(path) && MatchesSha256(path, qualification::renderHash);
    }
    bool Executable() const {
        auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
        auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
        return nt->Signature == IMAGE_NT_SIGNATURE && nt->FileHeader.Machine == IMAGE_FILE_MACHINE_AMD64 &&
            nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC &&
            nt->FileHeader.TimeDateStamp == qualification::timestamp &&
            nt->OptionalHeader.SizeOfImage == qualification::imageSize &&
            MatchesSha256(exe, qualification::executableHash);
    }
    bool Geography() const {
        for (const auto& asset : qualification::geography)
            if (!MatchesSha256(mod / asset.file, asset.sha256)) return false;
        return true;
    }
    bool Textures() const {
        if (!catalogue_textures::Load(exe.parent_path() / L"enshrouded.kfc")) return false;
        using namespace unlock_map_markers;
        static_assert(std::size(kOreIcons) == 261 && std::size(kOreLabels) == std::size(kOreIcons));
        for (size_t i = 0; i < std::size(kOreIcons); ++i) {
            catalogue_textures::Guid key;
            std::memcpy(key.data(), kOreIcons[i], key.size());
            if (key != catalogue_textures::Guid{} && !catalogue_textures::Has(key)) {
                char msg[160];
                std::snprintf(msg, sizeof(msg), "Catalogue texture unavailable for %s (row %zu, part 0)", kOreLabels[i], i);
                host.log(msg);
            }
        }
        return true;
    }
    bool Bindings() const {
        for (const auto& binding : qualification::mapBindings) {
            if (host.find(binding.signature, nullptr) != base + binding.anchor) return false;
            if (!binding.length) continue;
            uint8_t original[32]{};
            host.read(base + binding.entry, original, binding.length);
            if (std::memcmp(original, binding.original, binding.length)) return false;
        }
        // The tile pool alone consumes this table. Its lifecycle still needs live qualification.
        struct TileSite { const char* pattern; unsigned offset; bool follow; };
#define TILE_SITE(name, signature, offset, follow, key) {signature, offset, follow != 0},
        static constexpr TileSite sites[] = {MAP_NATIVE_TABLE(TILE_SITE)};
#undef TILE_SITE
        for (const auto& site : sites) {
            auto* hit = host.find(site.pattern, nullptr);
            if (!hit) return false;
            if (site.follow) {
                uint8_t op = 0;
                host.read(hit + site.offset, &op, 1);
                if (op != 0xe8) return false;
            }
        }
        return true;
    }
    bool Markers() const {
        uint8_t* text = nullptr;
        size_t size = 0;
        return unlock_map_markers::GameText(text, size) &&
            qualification::StockMarkerSites(text, size, reinterpret_cast<uintptr_t>(base));
    }
};
} // namespace

#ifdef UMM_TEARDOWN_EXPERIMENT
#include "experimental_activation.h"
GREENEYE_MOD_HOT {
#ifdef UMM_ACTIVATION_FIXTURE
    ActivationFixtureHot();
#endif
    static const GreeneyeHot callbacks{sizeof(GreeneyeHot), experiment::Prepare,
        unlock_map_markers::MapKeyPanelReloadReady, experiment::Resume};
    return &callbacks;
}
#endif
namespace unlock_map_markers {
bool SetMarkerUnlockPatches(bool on) {
#ifdef UMM_TEARDOWN_EXPERIMENT
    return experiment::SetMarkers(on);
#else
    // The production build has no active generation.
    return false;
#endif
}
} // namespace unlock_map_markers

GREENEYE_MOD_START {
    if (!greeneye::HostHasHooks(host) || host->side != kGreeneyeClient || !host->log || !host->find || !host->read) return false;
    try {
        wchar_t path[32768];
        const DWORD length = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
        if (!length || length >= std::size(path)) return false;
        ClientChecks checks{path, host->modDir, reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr)), *host};
#ifdef UMM_TEARDOWN_EXPERIMENT
#ifdef UMM_ACTIVATION_FIXTURE
        if (ActivationFixtureStart(host)) return true;
#else
        if (experiment::Start(host, checks, unlock_map_markers::InstallMapKeyPanelHook)) return true;
#endif
#else
        host->log(qualification::Inspect(checks));
#endif
    } catch (...) {
        host->log("Compatibility preflight could not finish");
    }
    // A declined generation can remain mapped. Release its temporary catalogue now.
    std::vector<catalogue_textures::Guid>().swap(catalogue_textures::available);
    return false;
}

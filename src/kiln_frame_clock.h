// Built against native/core/abi from the checksum-verified Kiln source release.
#pragma once
#ifdef _WIN32
#include <windows.h>
#endif
#include <kiln_greeneye.h>
#include <services/kiln_render.h>

namespace kiln_frames {
struct Clock {
    KilnOwner owner{};
    const KilnRenderApi* render{};

    bool Read(KilnRenderGpuFrames& f) const {
        f = {};
        f.size = sizeof(f);
        return owner && render && render->gpu_frames(&f) == KILN_OK && f.available == 1 &&
               f.next && f.completed <= f.submitted && f.submitted <= f.next;
    }
};

inline const char* Connect(KilnGreeneyeBridgeFn bridge, const void* token, KilnGreeneyeBridge& out) {
    out = {};
    out.size = sizeof(out);
    if (!bridge) return "kiln-greeneye.dll lacks kiln_greeneye_bridge";
    if (!token) return "Greeneye generation token missing";
    const auto result = bridge(token, &out);
    if (result == KILN_ERR_NOT_FOUND) return "Kiln bridge rejected this Greeneye generation token";
    if (result == KILN_ERR_UNAVAILABLE) return "Kiln bridge could not allocate the mod owner";
    if (result != KILN_OK) return "Kiln bridge rejected the v1 request";
    if (out.size < KILN_GREENEYE_BRIDGE_V1_SIZE || out.size > sizeof(out) || out.version < 1)
        return "Kiln bridge lacks the v1 result prefix";
    if (!out.owner) return "Kiln bridge supplied no owner";
    if (!out.api || out.api->size < offsetof(KilnApi, service) + sizeof(out.api->service))
        return "KilnApi table missing or too short for service";
    if (out.api->abi_version != KILN_ABI_VERSION) return "Unsupported KilnApi ABI (requires ABI 1)";
    if (!out.api->service) return "KilnApi.service missing";
    return nullptr;
}

inline const char* Render(const KilnGreeneyeBridge& out, Clock& clock) {
    clock = {};
    constexpr KilnStr name{KILN_RENDER_SERVICE, sizeof(KILN_RENDER_SERVICE) - 1};
    auto* render = static_cast<const KilnRenderApi*>(out.api->service(name, 8));
    if (!render) return "kiln.render service v8 or later unavailable";
    if (render->header.version < 8 || render->header.size < offsetof(KilnRenderApi, gpu_frames) + sizeof(render->gpu_frames))
        return "kiln.render lacks the v8 gpu_frames prefix";
    if (!render->gpu_frames) return "kiln.render.gpu_frames missing";
    clock = {out.owner, render};
    return nullptr;
}

#ifdef _WIN32
template<class Host>
inline const char* ConnectHost(const Host& host, KilnGreeneyeBridge& out) {
    HMODULE provider{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(host.find), &provider) || provider != GetModuleHandleA(KILN_GREENEYE_DLL))
        return "GreeneyeHost.find does not belong to the loaded kiln-greeneye.dll";
    auto bridge = reinterpret_cast<KilnGreeneyeBridgeFn>(GetProcAddress(provider, KILN_GREENEYE_BRIDGE_EXPORT));
    return Connect(bridge, host.token, out);
}

template<class Host>
inline Clock FromHost(const Host& host) {
    KilnGreeneyeBridge out{};
    Clock clock{};
    if (!ConnectHost(host, out)) Render(out, clock);
    return clock;
}
#endif
}

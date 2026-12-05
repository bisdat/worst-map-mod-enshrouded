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

inline Clock Resolve(KilnGreeneyeBridgeFn bridge, const void* token) {
    KilnGreeneyeBridge out{};
    out.size = sizeof(out);
    if (!token || !bridge || bridge(token, &out) != KILN_OK || out.version != 1 ||
        out.size != sizeof(out) || !out.api || !out.owner) return {};
    const auto* api = out.api;
    if (api->size < offsetof(KilnApi, service) + sizeof(api->service) ||
        api->abi_version != KILN_ABI_VERSION || !api->service) return {};
    constexpr KilnStr name{KILN_RENDER_SERVICE, sizeof(KILN_RENDER_SERVICE) - 1};
    auto* render = static_cast<const KilnRenderApi*>(api->service(name, 8));
    if (!render || render->header.size < offsetof(KilnRenderApi, gpu_frames) + sizeof(render->gpu_frames) ||
        render->header.version != 8 || !render->gpu_frames) return {};
    return {out.owner, render};
}
#ifdef _WIN32
template<class Host>
inline Clock FromHost(const Host& host) {
    HMODULE provider{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(host.find), &provider)) return {};
    auto bridge = provider ? reinterpret_cast<KilnGreeneyeBridgeFn>(
        GetProcAddress(provider, KILN_GREENEYE_BRIDGE_EXPORT)) : nullptr;
    return Resolve(bridge, host.token);
}
#endif
}

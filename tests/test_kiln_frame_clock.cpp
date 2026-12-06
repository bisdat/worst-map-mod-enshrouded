#include "../src/kiln_frame_clock.h"
#include <cassert>
#include <cstring>
#include <cstdio>
namespace {
int token;
KilnApi api{};
KilnRenderApi render{};
uint32_t bridgeVersion = 1;
uint32_t filled = sizeof(KilnGreeneyeBridge);
KilnOwner owner = 42;
bool hasRender = true;
bool ready = false;
unsigned samples = 0;
const void* KILN_CALL Service(KilnStr name, uint32_t version) {
    assert(version == 8 && name.len == 11 && !std::memcmp(name.ptr, "kiln.render", 11));
    return hasRender ? &render : nullptr;
}
KilnResult KILN_CALL Bridge(const void* caller, KilnGreeneyeBridge* out) {
    if (caller != &token) return KILN_ERR_NOT_FOUND;
    assert(out->size == sizeof(*out));
    *out = {filled, bridgeVersion, &api, owner};
    return KILN_OK;
}
KilnResult KILN_CALL Frames(KilnRenderGpuFrames* f) {
    assert(f->size == sizeof(*f));
    ++samples;
    if (!ready) return KILN_OK;
    f->available = 1;
    f->next = 77; f->completed = 72; f->submitted = 76;
    return KILN_OK;
}
}
int main() {
    api.size = sizeof(api); api.abi_version = KILN_ABI_VERSION; api.service = Service;
    render.header = {sizeof(render), 8};
    KilnGreeneyeBridge out{};
    kiln_frames::Clock clock{};
    assert(kiln_frames::Connect(nullptr, &token, out));
    assert(kiln_frames::Connect(Bridge, &api, out));
    owner = 0;
    assert(kiln_frames::Connect(Bridge, &token, out));
    owner = 42;
    filled = 16;
    assert(kiln_frames::Connect(Bridge, &token, out));
    filled = sizeof(out);
    bridgeVersion = 0;
    assert(kiln_frames::Connect(Bridge, &token, out));
    bridgeVersion = 2; // Later bridge fills only the caller's prefix.
    ++api.abi_version;
    assert(kiln_frames::Connect(Bridge, &token, out));
    --api.abi_version;
    api.size = offsetof(KilnApi, service);
    assert(kiln_frames::Connect(Bridge, &token, out));
    api.size = sizeof(api);
    api.service = nullptr;
    assert(kiln_frames::Connect(Bridge, &token, out));
    api.service = Service;
    assert(!kiln_frames::Connect(Bridge, &token, out));
    assert(kiln_frames::Render(out, clock));
    hasRender = false;
    assert(kiln_frames::Render(out, clock));
    hasRender = true;
    render.gpu_frames = Frames;
    render.header.version = 7;
    assert(kiln_frames::Render(out, clock));
    render.header.version = 9;
    render.header.size = offsetof(KilnRenderApi, gpu_frames);
    assert(kiln_frames::Render(out, clock));
    render.header.size = sizeof(render);
    assert(!kiln_frames::Render(out, clock));
    KilnRenderGpuFrames f{};
    assert(clock.owner == 42 && samples == 0);
    assert(!clock.Read(f) && samples == 1);
    ready = true;
    assert(clock.Read(f) && f.completed == 72 && f.next == 77);
    ready = false;
    assert(!clock.Read(f));
    std::puts("PASS: token, owner, missing bridge, short render v8, absent callback and unavailable sample");
}

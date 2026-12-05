#include "../src/kiln_frame_clock.h"
#include <cassert>
#include <cstring>
#include <cstdio>
namespace {
int token;
KilnApi api{};
KilnRenderApi render{};
bool ready = false;
unsigned samples = 0;
const void* KILN_CALL Service(KilnStr name, uint32_t version) {
    assert(version == 8 && name.len == 11 && !std::memcmp(name.ptr, "kiln.render", 11));
    return &render;
}
KilnResult KILN_CALL Bridge(const void* caller, KilnGreeneyeBridge* out) {
    if (caller != &token) return KILN_ERR_NOT_FOUND;
    assert(out->size == sizeof(*out));
    *out = {sizeof(*out), 1, &api, 42};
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
    assert(!kiln_frames::Resolve(nullptr, &token).owner);
    assert(!kiln_frames::Resolve(Bridge, &api).owner);
    assert(!kiln_frames::Resolve(Bridge, &token).owner);
    render.gpu_frames = Frames;
    render.header.size -= 8;
    assert(!kiln_frames::Resolve(Bridge, &token).owner);
    render.header.size = sizeof(render);
    auto clock = kiln_frames::Resolve(Bridge, &token);
    KilnRenderGpuFrames f{};
    assert(clock.owner == 42 && samples == 0);
    assert(!clock.Read(f) && samples == 1);
    ready = true;
    assert(clock.Read(f) && f.completed == 72 && f.next == 77);
    ready = false;
    assert(!clock.Read(f));
    std::puts("PASS: token, owner, missing bridge, short render v8, absent callback and unavailable sample");
}

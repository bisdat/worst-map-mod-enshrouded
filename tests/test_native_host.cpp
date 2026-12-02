// Mock host for the actual Windows DLL and the public SDK tables. No game process.
#include <windows.h>
#include "kiln_native.h"
#include "services/kiln_caps.h"
#include "services/kiln_hooks.h"
#include "services/kiln_ui.h"
#include "services/kiln_map.h"
#include "services/kiln_render.h"
#include "services/kiln_world.h"
#include "profile.h"
#include "../native/snapshot.h"
#include <cassert>
#include <cstring>
#include <string_view>
extern "C" __declspec(dllimport) int KILN_CALL kiln_native_init(const KilnNativeContext*);
namespace {
KilnApi api{};
KilnCapsApi caps{};
KilnHooksApi hooks{};
KilnUiApi ui{};
KilnRenderApi renderer{};
KilnMapApi map{};
KilnWorldApi world{};
KilnWrapStageFn stage{};
KilnUiFrameFn draw{};
KilnWorldEventFn life{};
KilnTickFn ticks[2]{};
std::string_view mode;
unsigned reads{}, rectangles{}, originals{}, wraps{}, entities{}, wanted{}, time_step{};
bool open = true, popup{}, shift{};
unsigned cyan{}, crosses{};
KilnMidFn observe{};
KilnUiTickFn finish{};
float mouse_x=50;

unsigned screen_frame=9;
uint32_t session = 3;
uint8_t marker[40]{}, vis[24]{};
int64_t transform[22]{};
int cursor{};
KilnStr s(const char* name) { return {name, std::strlen(name)}; }

void setup() {
    caps.header = {sizeof(caps), KILN_CAPS_VERSION};
    hooks.header = {sizeof(hooks), KILN_HOOKS_VERSION};
    ui.header = {sizeof(ui), KILN_UI_VERSION};
    map.header = {sizeof(map), KILN_MAP_VERSION};
    world.header = {sizeof(world), KILN_WORLD_VERSION};
    api.size = sizeof(api);
    api.abi_version = KILN_ABI_VERSION;
    api.log = [](KilnOwner, int, KilnStr line) { std::printf("%.*s\n", int(line.len), line.ptr); };
    api.build_info = [](KilnBuildInfo* b) -> KilnResult {
        b->kiln_version = s(mode == "runtime" ? "0.2.0-dev.32.9" : runtime_version);
        b->side = KILN_SIDE_CLIENT;
        b->hooks_enabled = b->verified = 1;
        std::memcpy(b->exe_sha256, client_hash, sizeof client_hash);
        if (mode == "hash") b->exe_sha256[0] ^= 1;
        return KILN_OK;
    };
    api.service = [](KilnStr n, unsigned) -> const void* {
        std::string_view name(n.ptr, n.len);
        if (name == KILN_WORLD_SERVICE) return &world;
        if (name == KILN_RENDER_SERVICE) return &renderer;
        if (name == KILN_MAP_SERVICE) return &map;
        if (name == KILN_UI_SERVICE) return &ui;
        if (name == KILN_HOOKS_SERVICE) return &hooks;
        if (name == KILN_CAPS_SERVICE) return &caps;
        return nullptr;
    };
    caps.find = [](KilnStr, KilnCapRow* r) -> KilnResult {
        r->state = mode == "cap" ? KILN_CAP_UNAVAILABLE : KILN_CAP_AVAILABLE; return 0;
    };
    hooks.scan = [](KilnStr pattern, uintptr_t* address, unsigned, unsigned* n) -> KilnResult {
        for (auto anchor : replication) if (std::string_view(pattern.ptr,pattern.len) == anchor.pattern) {
            *n = 1;
            *address = uintptr_t(GetModuleHandleW(nullptr)) + anchor.rva + (mode == "signature");
            return 0;
        }
        if (mode=="clip" && std::string_view(pattern.ptr,pattern.len).starts_with("0F 10 00")) {
            *n=1; *address=uintptr_t(GetModuleHandleW(nullptr))+0xc3b764; return 0;
        }
        return KILN_ERR_NOT_FOUND;
    };
    hooks.mid2_checked=[](KilnOwner,uintptr_t,const KilnHookOrder*,KilnMidFn fn,void*,KilnHandle* h,unsigned*)->KilnResult {
        observe=fn; *h=20; return 0;
    };
    hooks.read=[](uintptr_t addr,void* out,size_t n)->KilnResult {
        if (addr==1 && n==16) { float r[]={0,0,1000,1000}; std::memcpy(out,r,n); return 0; }
        if (addr==2+0xf8 || addr==2+0x542e8) { std::memset(out,0,n); return 0; }
        return KILN_ERR_NOT_FOUND;
    };
    ui.subscribe_ui_tick=[](KilnOwner,KilnUiTickFn fn,void*,KilnHandle* h)->KilnResult { finish=fn; *h=6; return 0; };
    ui.pointer=[](KilnUiPointer* p){ p->flags=KILN_UI_POINTER_VALID; p->x=mouse_x; p->y=50; return true; };
    ui.key_mods=[]()->uint32_t { return shift ? KILN_UI_MOD_SHIFT : 0; };
    hooks.code_state = [](uintptr_t, size_t, unsigned* state, uint64_t*) -> KilnResult {
        *state = mode == "foreign" ? KILN_CODE_FOREIGN : KILN_CODE_ORIGINAL; return 0;
    };
    api.subscribe_world = [](KilnOwner, KilnWorldEventFn f, void*, KilnHandle* h) -> KilnResult {
        life = f; *h = 1; return 0;
    };
    api.subscribe_world_tick = [](KilnOwner, unsigned k, int phase, KilnTickFn f, void*, KilnHandle* h) -> KilnResult {
        assert(k == KILN_WORLD_CLIENT); ticks[phase] = f; *h = phase+2;
        return mode == "register" && phase == KILN_TICK_POST ? KILN_ERR_UNAVAILABLE : KILN_OK;
    };
    ui.subscribe_frame = [](KilnOwner, KilnUiFrameFn f, void*, KilnHandle* h) -> KilnResult {
        draw = f; *h = 4; return 0;
    };
    renderer.header = {sizeof(renderer),KILN_RENDER_VERSION};
    renderer.acquire_frames = [](KilnOwner o,KilnHandle* h)->KilnResult {
        assert(o==1 && !wanted);
        if (mode=="demand") return KILN_ERR_UNAVAILABLE;
        wanted=1; *h=77; return 0;
    };
    renderer.release = [](KilnHandle h)->KilnResult {
        assert(h==77 && wanted); wanted=0; return 0;
    };
    ui.draw_rect = [](float x, float y, float right, float bottom, unsigned color, float, int) {
        if(color==0x00ffffff) { ++cyan; return; }
        if(color==0xff40ffff) { assert((x+right)/2==50 && (y+bottom)/2==50); ++crosses; return; }
        assert((x+right)/2 == 50 && (y+bottom)/2 == 75); ++rectangles;
    };
    ui.popups = [](KilnUiPopups* p)->KilnResult { p->frame=screen_frame; p->available=1; p->flags=popup; return 0; };
    ui.screen = [](KilnUiScreen* o) -> KilnResult {
        o->available = 1; o->frame = screen_frame; o->ui_state = KILN_UI_STATE_PLAY; o->hud_screen = KILN_UI_HUD_MAP; return 0;
    };
    map.view = [](KilnMapView* v) -> KilnResult {
        v->flags = open ? 7 : 0; v->frame = 9; v->session = session; v->hud_screen = KILN_UI_HUD_MAP;
        v->world_width = v->world_depth = v->map_width = v->map_height = 100;
        v->viewport_width = v->viewport_height = v->clip_width = v->clip_height = 100;
        v->pixels_per_unit = 1;
        if (mode=="clip") {
            v->flags=open ? 13 : 0;
            v->viewport_width=v->viewport_height=v->map_width=v->map_height=v->canvas_width=v->canvas_height=1000;
            v->cursor_x=v->cursor_z=50;
        }
        return 0;
    };
    world.game_program_find = [](unsigned k, KilnStr name) -> int {
        assert(k == KILN_WORLD_CLIENT && std::string_view(name.ptr,name.len) == "replicate_map_markers_for_ui"); return 7;
    };
    world.game_program_info = [](unsigned, int, KilnGameProgramInfo* p) -> KilnResult {
        p->flags = KILN_GAME_PROGRAM_GAME; p->update_rva = replication[0].rva; p->desc_flags = 0x201; return 0;
    };
    world.game_program_contract = [](unsigned, int, unsigned* c, char*, unsigned, unsigned*) -> KilnResult {
        *c = mode == "contract" ? 0 : 0xbb026310; return 0;
    };
    world.game_program_list = [](unsigned, int, int list, KilnStr* names, unsigned) {
        if (list == KILN_GAME_LIST_READ_OPT) { names[0] = s("MapMarkerVisibilityState"); return 1; }
        names[0] = s("RenderTransform"); names[1] = s("MapMarker"); return 2;
    };
    world.game_program_wrap = [](KilnOwner, unsigned k, int i, int kind, int, KilnWrapStageFn f, void*, KilnHandle* h) -> KilnResult {
        assert(k == KILN_WORLD_CLIENT && i == 7 && kind == KILN_WRAP_BEFORE);
        if (mode == "refusal") return KILN_ERR_UNAVAILABLE;
        stage = f; *h = 5; ++wraps; return 0;
    };
    world.game_wrap_info = [](KilnHandle, KilnGameWrapInfo* i) -> KilnResult {
        i->state = KILN_WRAP_ACTIVE; i->entities = entities;
        if (mode == "budget" && reads) i->disabled = KILN_WRAP_BUDGET;
        return 0;
    };
    world.game_program_unwrap = [](KilnHandle) -> KilnResult { stage = nullptr; return 0; };
    world.game_slice_iterate = [](KilnGameSlice* slice, KilnSliceEntityFn each, void* u) -> KilnResult {
        int saved = cursor;
        uint64_t iter{};
        for (cursor = 0; unsigned(cursor) < slice->count; ++cursor)
            if (each(&iter, cursor, 11, u)) break;
        cursor = saved;
        return 0;
    };
    world.game_slice_slot = [](KilnGameSlice*, const uint64_t*, int list, int i, unsigned* size, uint8_t* write) -> void* {
        ++reads; *write = 0;
        if (list == KILN_GAME_LIST_READ_OPT) { *size = sizeof(vis); return vis; }
        assert(list == KILN_GAME_LIST_READ);
        if (i == 1) { *size = mode == "layout" ? 16 : sizeof(marker); return marker; }
        assert(i == 0); *size = sizeof(transform); return transform;
    };
}

void event(unsigned kind) {
    KilnWorldEvent e{sizeof(e),kind,KILN_WORLD_CLIENT,session}; life(&e,nullptr);
}
void tick() {
    KilnTickInfo t{sizeof(t), KILN_WORLD_CLIENT, ++time_step};
    ticks[0](&t,nullptr);
    KilnGameSlice slice{sizeof(slice),KILN_WORLD_CLIENT};
    slice.count = 1; slice.step = t.step; slice.program_index = 7; slice.stage = KILN_WRAP_BEFORE;
    if (stage) { stage(&slice,nullptr); ++entities; }
    assert(cursor == 0 && slice.count == 1);
    ++originals; // only the mock scheduler invokes the vanilla update
    ticks[1](&t,nullptr);
}
void render() {
    KilnUiFrame f{sizeof(f),100,100}; draw(&f,nullptr);
}
}

int main(int argc, char** argv) {
    assert(argc == 2); mode = argv[1]; setup();
    KilnNativeContext context{sizeof(context), KILN_NATIVE_ABI_VERSION, KILN_NATIVE_PHASE_BOOT, KILN_SIDE_CLIENT, &api, 1};
    context.hooks_enabled = 1;
    if (mode == "abi") --world.header.size;
    if(mode=="clip") {
        SetEnvironmentVariableA("WORST_MAP_INDICATOR","1");
        SetEnvironmentVariableA("WORST_MAP_SYNTHETIC","1");
        vis[0]=2;
    }
    int rc = kiln_native_init(&context);
    if (mode == "runtime" || mode == "hash" || mode == "abi" || mode == "cap" || mode == "signature" || mode == "foreign") {
        assert(rc == KILN_NATIVE_INIT_UNSUPPORTED && !stage && !draw); return 0;
    }
    if (mode == "register") {
        assert(rc == KILN_NATIVE_INIT_FAILED); event(KILN_WORLD_STARTED); tick(); render();
        assert(!wraps && !reads && !rectangles && !wanted); return 0;
    }
    assert(rc == 0);
    marker[0] = 1;
    std::memcpy(marker+16, worst_map::obelisk.data(), 16);
    transform[0] = int64_t(50)<<32; transform[2] = int64_t(25)<<32;
    event(KILN_WORLD_STARTED); render(); assert(!rectangles && !wanted);
    tick(); tick(); render();
    if (mode=="clip") {
        assert(cyan==1 && !crosses && observe && finish && !rectangles);
        KilnRegisters regs{}; regs.rax=1; regs.rdi=2;
        KilnUiScreen sc{sizeof(sc)}; ui.screen(&sc);
        observe(&regs,nullptr); finish(&sc,nullptr);
        render(); assert(!crosses);
        shift=true; render(); assert(crosses==2 && !rectangles);
        popup=true; render(); assert(crosses==2); popup=false;
        mouse_x=60; render(); assert(crosses==2); mouse_x=50;
        finish(&sc,nullptr); render(); assert(crosses==2);
        event(KILN_WORLD_STOPPING); render(); assert(crosses==2);
        return 0;
    }
    assert(originals == 2 && marker[0] == 1 && vis[0] == 0);
    if (mode == "contract" || mode == "refusal") { assert(!wraps && !reads && !rectangles); return 0; }
    if (mode == "demand") { assert(!reads && !rectangles && !wanted); return 0; }
    if (mode == "layout" || mode == "budget") { assert(reads && !rectangles); return 0; }
    assert(mode == "normal" && wraps == 1 && reads && rectangles == 1 && wanted);
    ++screen_frame; render(); assert(rectangles == 1); --screen_frame;
    open = false; render(); assert(rectangles == 1);
    open = true; vis[0] = 2; tick(); render(); assert(rectangles == 1);
    vis[0] = 0; tick(); render(); assert(rectangles == 2);
    event(KILN_WORLD_STOPPING); render(); assert(rectangles == 2 && !wanted);
    ++session; event(KILN_WORLD_STARTED); render(); assert(rectangles == 2);
    tick(); tick(); render(); assert(rectangles == 3 && wraps == 2);
}

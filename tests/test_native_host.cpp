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
#include <cmath>
#include <cstring>
#include <string_view>
#include <string>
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
float mouse_x=1280;
bool center_mode() { return mode=="center" || mode=="control_refused"; }
constexpr uintptr_t control_rvas[]{0xc3bb09,0xc3f9e0,0xc3e52f,0xc3e1c8};
struct ControlCallback { KilnMidFn fn{}; void* user{}; } controls[4];
constexpr uintptr_t layer_rvas[]{0xc3c198,0xc3bcc9,0xc3bd3c};
ControlCallback layers[3];
bool occluded{}, no_cursor{}, narrow_native_clip{}, full_native_clip{}, late_menu{}, late_target{}, fail_read{};
unsigned green{};

std::string log_text;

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
    api.log = [](KilnOwner, int, KilnStr line) { log_text.append(line.ptr,line.len).push_back('\n'); std::printf("%.*s\n", int(line.len), line.ptr); };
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
        if (std::string_view(pattern.ptr,pattern.len).starts_with("0F 10 00")) {
            *n=1; *address=uintptr_t(GetModuleHandleW(nullptr))+0xc3b764; return 0;
        }
        {
            const char* starts[]{"48 8D 4C","41 0F 10 16","41 0F 10 1E","4C 8D 8D"};
            for (unsigned i=0;i<4;++i) if (std::string_view(pattern.ptr,pattern.len).starts_with(starts[i])) {
                *n=1; *address=uintptr_t(GetModuleHandleW(nullptr))+control_rvas[i];
                if (mode=="control_refused" && i==2) ++*address;
                return 0;
            }
        }
        const char* prefix[]{"45 84 F6","0F 85 78","89 85 C0"};
        for (unsigned i=0;i<3;++i) if (std::string_view(pattern.ptr,pattern.len).starts_with(prefix[i])) {
            *n=1; *address=uintptr_t(GetModuleHandleW(nullptr))+layer_rvas[i];
            if (mode=="foreground_refused" && i==2) return KILN_ERR_UNAVAILABLE;
            return 0;
        }
        return KILN_ERR_NOT_FOUND;
    };
    hooks.mid2_checked=[](KilnOwner,uintptr_t site,const KilnHookOrder*,KilnMidFn fn,void* user,KilnHandle* h,unsigned*)->KilnResult {
        auto rva=site-uintptr_t(GetModuleHandleW(nullptr));
        for (unsigned i=0;i<4;++i) if (rva==control_rvas[i]) {
            controls[i]={fn,user}; *h=21+i; return 0;
        }
        for (unsigned i=0;i<3;++i) if (rva==layer_rvas[i]) {
            layers[i]={fn,user}; *h=30+i; return 0;
        }
        assert(rva==0xc3b764); observe=fn; *h=20; return 0;
    };
    hooks.read=[](uintptr_t addr,void* out,size_t n)->KilnResult {
        if (n==16) {
            if (addr==0x1018) addr=5;
            const float boxes[][4]={{0,.8f,1920,1080},{0,0,800,100},{0,250,200,500},
                                    {1600,300,240,420},{0,900,1920,180},{930,500,100,100}};
            if (addr>=1 && addr<=5) { std::memcpy(out,boxes[occluded && addr==3 ? 5 : addr-1],n); return 0; }
        }
        if (addr==20+0xf8 && !fail_read) { *static_cast<uint8_t*>(out)=late_menu; return 0; }
        if (addr==20+0x542e8) { *static_cast<uintptr_t*>(out)=late_target; return 0; }
        if (addr==2+0xf8 || addr==2+0x542e8) { std::memset(out,0,n); return 0; }
        return KILN_ERR_NOT_FOUND;
    };
    ui.subscribe_ui_tick=[](KilnOwner,KilnUiTickFn fn,void*,KilnHandle* h)->KilnResult { finish=fn; *h=6; return 0; };
    ui.pointer=[](KilnUiPointer* p){ p->flags=KILN_UI_POINTER_VALID; assert(mode=="clip" || center_mode()); p->x=mouse_x; p->y=720; return true; };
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
        if(color==0xff40ffff) { assert(std::abs((x+right)/2-1280)<.001f &&
                                      std::abs((y+bottom)/2-720)<.001f); ++crosses; return; }
        assert(std::abs((x+right)/2-1280)<.001f && std::abs((y+bottom)/2-720)<.001f);
        if (color==0x79db69ff) ++green;
        ++rectangles;
    };
    ui.popups = [](KilnUiPopups* p)->KilnResult { p->frame=screen_frame; p->available=1; p->flags=popup; return 0; };
    ui.screen = [](KilnUiScreen* o) -> KilnResult {
        o->available = 1; o->frame = screen_frame; o->ui_state = KILN_UI_STATE_PLAY; o->hud_screen = KILN_UI_HUD_MAP; return 0;
    };
    map.view = [](KilnMapView* v) -> KilnResult {
        v->frame = 9; v->session = session; v->hud_screen = KILN_UI_HUD_MAP;
        v->flags=open ? (no_cursor ? 5 : 13) : 0;
        v->clip_width=v->clip_height=0;
        if (full_native_clip) { v->flags |= 2; v->clip_width=1920; v->clip_height=1080; }
        if (narrow_native_clip) { v->flags |= 2; v->clip_width=v->clip_height=60; }
        v->world_width=v->world_depth=10240; v->zoom=.4f;
        v->map_x=-1990.77f; v->map_y=-2698.77f; v->map_width=v->map_height=4096;
        v->canvas_width=1920; v->canvas_height=1080; v->viewport_width=2560; v->viewport_height=1440;
        v->pixels_per_unit=4.f/3; v->cursor_x=7376.925f; v->cursor_z=2143.075f;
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
    KilnUiFrame f{sizeof(f),100,100};
    f.width=2560; f.height=1440; f.dpi_scale=1.5f;
    draw(&f,nullptr);
}
enum class LayerCase { idle, missing_context, hover, controller, missing_branch, awaiting_color,
                       transparent, fading, unexpected_color, duplicate_context, duplicate_panel, moving_filter, moving_locator, open_control };
void collect_controls(unsigned mask=15, LayerCase scenario=LayerCase::idle) {
    KilnRegisters regs{}; regs.rax=1; regs.rdi=2;
    observe(&regs,nullptr);
    for (unsigned i=0;i<4;++i) if ((mask & (1u<<i)) && controls[i].fn) {
        regs.rax=regs.r14=i+2;
        // Use a real nonzero mock base for the hints stack local.
        regs.rbp=0x1000;
        float filter = scenario==LayerCase::moving_filter ? .25f : 0.f;
        float locator = scenario==LayerCase::moving_locator ? .125f : 0.f;
        std::memcpy(regs.xmm15.bytes,&filter,sizeof filter);
        std::memcpy(regs.xmm10.bytes,&locator,sizeof locator);
        regs.r12 = scenario==LayerCase::open_control;
        controls[i].fn(&regs,controls[i].user);
    }
    auto emit=[&](unsigned i) { layers[i].fn(&regs,layers[i].user); };
    if (scenario==LayerCase::duplicate_panel) observe(&regs,nullptr);
    regs.rdi=scenario==LayerCase::hover; regs.r14=scenario==LayerCase::controller;
    if (scenario!=LayerCase::missing_context) emit(0);
    if (scenario==LayerCase::duplicate_context) emit(0);
    regs.rdi=20;
    if (scenario==LayerCase::transparent || scenario==LayerCase::awaiting_color || scenario==LayerCase::fading)
        regs.rflags=0x40;
    if (scenario!=LayerCase::missing_branch) emit(1);
    if (scenario==LayerCase::transparent || scenario==LayerCase::fading || scenario==LayerCase::unexpected_color) {
        regs.rax=scenario==LayerCase::fading ? 0x01000000 : 0;
        emit(2);
    }
    KilnUiScreen sc{sizeof(sc)}; ui.screen(&sc); finish(&sc,nullptr);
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
    if (center_mode()) {
        SetEnvironmentVariableA("WORST_MAP_CENTER_TEST","1");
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
    transform[0] = int64_t(7376.925 * 4294967296.);
    transform[2] = int64_t(2143.075 * 4294967296.);
    if (mode=="normal" || mode=="foreground_refused") {
        std::memcpy(marker,worst_map::sunsimmer.data(),16);
        std::memcpy(marker+16,worst_map::farm.data(),16);
        no_cursor=true;
        ui.pointer=nullptr; ui.key_mods=nullptr;
    }
    event(KILN_WORLD_STARTED); render(); assert(!rectangles && !wanted);
    tick(); tick(); render();
    if (center_mode()) {
        assert(observe && finish && !crosses && !rectangles);
        mouse_x=100; // Only the horizontal axis disagrees.
        collect_controls(); render(); assert(!crosses); // no Shift, automatic layout still audited
        shift=true;
        collect_controls(7); render(); assert(!crosses);
        occluded=true; collect_controls(); render(); assert(!crosses); occluded=false;
        collect_controls(); render();
        if (mode=="control_refused") { assert(!crosses); event(KILN_WORLD_STOPPING); return 0; }
        assert(crosses==2 && !rectangles);
        no_cursor=true; render(); assert(crosses==4);
        popup=true; render(); assert(crosses==4); popup=false;
        ++screen_frame; render(); assert(crosses==4); --screen_frame;
        narrow_native_clip=true; render(); assert(crosses==4); narrow_native_clip=false;
        shift=false; render(); assert(crosses==4);
        shift=true; event(KILN_WORLD_STOPPING); render(); assert(crosses==4 && !wanted);
        assert(std::string_view(log_text).find("outside_viewport=0 outside_panel=0 horizontal=1 vertical=0")!=std::string_view::npos);
        assert(std::string_view(log_text).find("layout_ready=4 layout_missing=1 layout_blocked=2 admitted=2")!=std::string_view::npos);
        assert(std::string_view(log_text).find("projected=1280.00,720.00 pointer=100.00,720.00 delta=1180.00,0.00")!=std::string_view::npos);
        return 0;
    }
    if (mode=="clip") {
        assert(cyan==1 && !crosses && observe && finish && !rectangles);
        collect_controls();
        KilnUiScreen sc{sizeof(sc)}; ui.screen(&sc);
        render(); assert(!crosses);
        shift=true; render(); assert(crosses==2 && !rectangles);
        popup=true; render(); assert(crosses==2); popup=false;
        mouse_x=1200; render(); assert(crosses==2); mouse_x=1280;
        finish(&sc,nullptr); render(); assert(crosses==2);
        event(KILN_WORLD_STOPPING); render(); assert(crosses==2);
        return 0;
    }
    assert(originals == 2 && marker[0] == ((mode=="normal" || mode=="foreground_refused") ? worst_map::sunsimmer[0] : 1) && vis[0] == 0);
    if (mode == "contract" || mode == "refusal") { assert(!wraps && !reads && !rectangles); return 0; }
    if (mode == "demand") { assert(!reads && !rectangles && !wanted); return 0; }
    if (mode == "layout" || mode == "budget") { assert(reads && !rectangles); return 0; }
    assert(!rectangles);
    if (mode=="foreground_refused") {
        full_native_clip=true; collect_controls(); render();
        assert(!rectangles && !layers[2].fn && wraps && reads);
        return 0;
    }
    for (auto blocked : {LayerCase::missing_context, LayerCase::hover, LayerCase::controller,
                         LayerCase::missing_branch, LayerCase::awaiting_color, LayerCase::fading,
                         LayerCase::unexpected_color, LayerCase::duplicate_context, LayerCase::duplicate_panel,
                         LayerCase::moving_filter, LayerCase::moving_locator, LayerCase::open_control}) {
        collect_controls(15,blocked); render(); assert(!rectangles);
    }
    late_menu=true; collect_controls(); render(); assert(!rectangles); late_menu=false;
    late_target=true; collect_controls(); render(); assert(!rectangles); late_target=false;
    fail_read=true; collect_controls(); render(); assert(!rectangles); fail_read=false;
    collect_controls(7); render(); assert(!rectangles);
    narrow_native_clip=true; collect_controls(); render(); assert(!rectangles); narrow_native_clip=false;
    collect_controls(15,LayerCase::transparent); render(); assert(green==1);
    assert(mode == "normal" && wraps == 1 && reads && rectangles == 1 && wanted);
    ++screen_frame; render(); assert(rectangles == 1); --screen_frame;
    open = false; render(); assert(rectangles == 1);
    open = true; vis[0] = 2; tick(); render(); assert(rectangles == 1);
    vis[0] = 0; full_native_clip=true; tick(); render(); assert(rectangles == 2);
    event(KILN_WORLD_STOPPING); render(); assert(rectangles == 2 && !wanted);
    ++session; event(KILN_WORLD_STARTED); render(); assert(rectangles == 2);
    tick(); tick(); render(); assert(rectangles==2); collect_controls(); render(); assert(rectangles == 3 && wraps == 2);
}

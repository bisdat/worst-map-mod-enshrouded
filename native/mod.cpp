#include "kiln_native.h"
#include "services/kiln_caps.h"
#include "services/kiln_hooks.h"
#include "services/kiln_ui.h"
#include "services/kiln_world.h"
#include "profile.h"
#include "projection.h"
#include "map_clip.h"
#include "services/kiln_render.h"
#include "snapshot.h"
#include <cstdio>
#include <cstring>
#include <string_view>
#ifdef _WIN32
#include <windows.h>
#endif

namespace {
using namespace worst_map;
constexpr auto client = KILN_WORLD_CLIENT;
constexpr char program[] = "replicate_map_markers_for_ui";
KilnOwner owner{};
const KilnApi* api{};
const KilnWorldApi* world{};
const KilnMapApi* map{};
const KilnUiApi* ui{};
const KilnRenderApi* renderer{};
KilnHandle frame_handle{};
bool indicator{}, synthetic{}, clip_probe{}, center_test{};
std::atomic<bool> drawing_active{};
Snapshots snapshots;
std::atomic<bool> initialized{};
std::atomic<uint64_t> capture_step{}, session{};
std::atomic<unsigned> last_drawn{};
std::mutex control; // Pre, Post, lifecycle only. Workers never acquire this.
KilnHandle wrap{};
int index = -1, marker_slot = -1, transform_slot = -1, visibility_slot = -1;
bool refused{}, announced{};
uint64_t publications{}, drops{}, faults{}, starting_entities{};

KilnStr str(const char* s) { return {s, std::strlen(s)}; }
void report(const char* text) { api->log(owner, KILN_LOG_INFO, str(text)); }
template<class... Args> void report(const char* format, Args... args) {
    char text[512];
    std::snprintf(text, sizeof text, format, args...);
    api->log(owner, KILN_LOG_INFO, str(text));
}
template<class T> const T* service(const char* name, unsigned version) {
    auto table = static_cast<const T*>(api->service(str(name), version));
    return table && table->header.size >= sizeof(T) && table->header.version >= version ? table : nullptr;
}

int slot(int list, const char* name) {
    KilnStr names[32]{};
    int count = world->game_program_list(client, index, list, names, 32);
    if (count > 32) return -1;
    for (int i = 0; i < count; ++i)
        if (names[i].len == std::strlen(name) && !std::memcmp(name, names[i].ptr, names[i].len)) return i;
    return -1;
}

struct SliceCopy {
    KilnGameSlice* slice;
    Row* rows;
    unsigned copied{};
    bool failed{};
};
uint32_t KILN_CALL copy_row(uint64_t* iterator, uint32_t row, KilnEntity, void* user) {
    auto& batch = *static_cast<SliceCopy*>(user);
    uint32_t ms{}, ts{}, vs{};
    auto read = [&](int list, int i, uint32_t& size) {
        uint8_t writable{};
        auto p = world->game_slice_slot(batch.slice, iterator, list, i, &size, &writable);
        if (writable) batch.failed = true;
        return static_cast<const uint8_t*>(p);
    };
    auto marker = read(KILN_GAME_LIST_READ, marker_slot, ms);
    auto transform = read(KILN_GAME_LIST_READ, transform_slot, ts);
    auto vis = read(KILN_GAME_LIST_READ_OPT, visibility_slot, vs);
    if (batch.failed || row != batch.copied || row >= batch.slice->count ||
        !marker || ms != 40 || !transform || ts != 176 || vs != 24) {
        batch.failed = true;
        return 1;
    }
    auto& out = batch.rows[row];
    std::memcpy(out.id.data(), marker, 16);
    std::memcpy(out.type.data(), marker + 16, 16);
    out.type_hash = hash(out.type);
    out.visibility = vis ? *vis : 2;
    uint32_t dungeon_id;
    std::memcpy(&dungeon_id, marker + 32, sizeof dungeon_id);
    out.dungeon = dungeon_id != 0 || marker[36] != 0;
    int64_t xyz[3];
    std::memcpy(xyz, transform, sizeof xyz);
    for (unsigned i = 0; i < 3; ++i) out.position[i] = double(xyz[i]) / 4294967296.0;
    ++batch.copied;
    return 0;
}
void KILN_CALL before(KilnGameSlice* slice, void*) {
    if (!initialized.load() || !slice || slice->size < sizeof(*slice) || !slice->step ||
        slice->step != capture_step.load(std::memory_order_acquire)) return;
    if (slice->world_kind != client || slice->stage != KILN_WRAP_BEFORE || slice->program_index != index) {
        snapshots.reject(Snapshots::slice_context);
        return;
    }
    auto rows = snapshots.reserve(slice->count);
    if (!rows || !slice->count) return;
    SliceCopy batch{slice, rows};
    if (world->game_slice_iterate(slice, copy_row, &batch) != KILN_OK ||
        batch.failed || batch.copied != slice->count) snapshots.reject(Snapshots::slot_or_iterator);
}
void render_report();
void disable(const char* reason) {
    capture_step = 0;
    snapshots.invalidate(0);
    drawing_active=false;
    if (frame_handle) renderer->release(frame_handle);
    frame_handle = 0;
    refused = true;
    report("marker feature disabled: %s", reason);
}
void KILN_CALL lifecycle(const KilnWorldEvent* e, void*) {
    if (!initialized || !e || e->size < sizeof(*e) || e->kind != client) return;
    std::lock_guard lock(control);
    capture_step = 0;
    last_drawn = 0;
    session = e->event == KILN_WORLD_STARTED ? e->session : 0;
    snapshots.invalidate(session);
    if (!session) render_report();
    drawing_active=false;
    if (frame_handle) renderer->release(frame_handle);
    frame_handle = 0;
    if (wrap) world->game_program_unwrap(wrap);
    wrap = 0;
    refused = announced = false;
    publications = drops = 0;
    report("client session %u event %u: snapshot invalidated", e->session, e->event);
}

bool register_wrap() {
    index = world->game_program_find(client, str(program));
    KilnGameProgramInfo info{sizeof(info)};
    uint32_t contract{};
    if (index < 0 || world->game_program_info(client, index, &info) != KILN_OK ||
        info.flags != KILN_GAME_PROGRAM_GAME || info.update_rva != replication[0].rva ||
        info.desc_flags != 0x201 || world->game_program_contract(client, index, &contract, nullptr, 0, nullptr) ||
        contract != 0xbb026310u) return false;
    marker_slot = slot(KILN_GAME_LIST_READ, "MapMarker");
    transform_slot = slot(KILN_GAME_LIST_READ, "RenderTransform");
    visibility_slot = slot(KILN_GAME_LIST_READ_OPT, "MapMarkerVisibilityState");
    if (marker_slot < 0 || transform_slot < 0 || visibility_slot < 0) return false;
    report("verified %s RVA %llx contract %08x", program, (unsigned long long)info.update_rva, contract);
    if (world->game_program_wrap(owner, client, index, KILN_WRAP_BEFORE, 0, before, nullptr, &wrap) || !wrap)
        return false;
    report("client Before wrap registered");
    return true;
}

void KILN_CALL pre(const KilnTickInfo* tick, void*) {
    if (!initialized || !tick || tick->size < sizeof(*tick) || tick->world_kind != client) return;
    std::lock_guard lock(control);
    if (!session || refused) return;
    if (!wrap) {
        if (!register_wrap()) disable("replication descriptor, slot or wrap registration refused");
        return;
    }
    KilnGameWrapInfo info{sizeof(info)};
    if (world->game_wrap_info(wrap, &info) || info.disabled || info.state > KILN_WRAP_ACTIVE) {
        report("wrap state %u reason %u disabled %u", info.state, info.reason, info.disabled);
        disable("client Before wrap unavailable");
        return;
    }
    if (info.state != KILN_WRAP_ACTIVE) return;
    if (!announced) {
        report("client Before wrap active for session %llu", (unsigned long long)session.load());
        announced = true;
        if (renderer->acquire_frames(owner, &frame_handle) || !frame_handle) {
            disable("overlay frame acquisition failed");
            return;
        }
    }
    drawing_active=true;
    starting_entities = info.entities;
    faults = info.faults;
    snapshots.begin();
    capture_step.store(tick->step, std::memory_order_release);
}
void KILN_CALL post(const KilnTickInfo* tick, void*) {
    if (!initialized || !tick || tick->size < sizeof(*tick) || tick->world_kind != client) return;
    std::lock_guard lock(control);
    if (capture_step.exchange(0) != tick->step || !tick->step) return;
    KilnGameWrapInfo info{sizeof(info)};
    if (world->game_wrap_info(wrap, &info) || info.state != KILN_WRAP_ACTIVE ||
        info.disabled || info.faults != faults) {
        disable("wrap fault, budget or revocation during capture");
        return;
    }
    Stats s = snapshots.publish(session, info.entities - starting_entities);
    ++publications;
    drops += s.rejection != 0;
    if (s.rejection & (Snapshots::slot_or_iterator | Snapshots::slice_context)) {
        disable("unexpected component size, iterator result or callback context");
        return;
    }
    if (publications == 1 || publications % 600 == 0) render_report();
    if (publications == 1 || publications % 600 == 0 || (s.rejection && drops == 1))
        report("snapshot step %llu batches %llu dropped %llu rejection %u rows %u candidates %u vanilla %u duplicates %u unsupported %u example %08x invalid %u shown %u last_drawn %u threads %u farms %u mines %u",
               (unsigned long long)tick->step, (unsigned long long)publications, (unsigned long long)drops,
               s.rejection, s.rows, s.candidates, s.vanilla, s.duplicates, s.unsupported, s.example_type, s.invalid, s.shown, last_drawn.load(), info.threads,s.farms,s.mines);
}

// Map-menu draw pass, before MOVUPS XMM0,[RAX]. UiNodeRect returned RAX.
constexpr uintptr_t vignette_rva = 0xc3b764;
constexpr char vignette_signature[] = "0F 10 00 F3 0F 11 7C 24 20 0F 11 45 B0 C7 45 B8 00 00 C8 43";
const KilnHooksApi* clip_hooks{};
enum class Foreground { pending, context_clear, await_color, clear, moving_control, marker_ui, menu, fade, ambiguous };
bool layout_installed{};
struct PanelObservation {
    MapPanel panel{};
    uint64_t generation{}, frame{};
    std::array<MapPanel,4> controls{};
    unsigned seen{};
    Foreground foreground{};
    bool started{};
};
thread_local PanelObservation pending_panel;
PanelObservation completed_panel;
std::mutex panel_mutex;

void KILN_CALL observe_panel(KilnRegisters* regs, void*) {
    if (pending_panel.started) { pending_panel.foreground = Foreground::ambiguous; return; }
    pending_panel.started = true;
    if (!initialized || !regs || !regs->rax || !regs->rdi) return;
    const auto generation = session.load();
    uint8_t submenu{};
    uintptr_t context{};
    MapPanel panel{};
    if (generation && !clip_hooks->read(regs->rdi+0xf8, &submenu, sizeof submenu) && !submenu &&
        !clip_hooks->read(regs->rdi+0x542e8, &context, sizeof context) && !context &&
        !clip_hooks->read(regs->rax, &panel, sizeof panel)) {
        pending_panel.panel = panel;
        pending_panel.generation = generation;
    }
}

void KILN_CALL complete_panel(const KilnUiScreen* screen, void*) {
    auto sample = pending_panel;
    pending_panel = {};
    if (screen && screen->size >= sizeof(*screen) && screen->available &&
        screen->ui_state == KILN_UI_STATE_PLAY && screen->hud_screen == KILN_UI_HUD_MAP)
        sample.frame = screen->frame;
    std::lock_guard lock(panel_mutex);
    completed_panel = sample;
}

enum class Control { stats, locator, filter, hints };
struct ControlSite { Control kind; uintptr_t rva; const char* signature; };
ControlSite control_sites[] = {
    {Control::stats,   0xc3bb09, "48 8D 4C 24 60 0F 10 30 0F C6 F6 AA"},
    {Control::locator, 0xc3f9e0, "41 0F 10 16 48 8D 95 B0 00 00 00 41 B1 01"},
    {Control::filter,  0xc3e52f, "41 0F 10 1E 45 33 C9 48 8D 55 40 41 0F 28 D7"},
    {Control::hints,   0xc3e1c8, "4C 8D 8D 28 06 00 00 48 8D 55 18 48 8D 8D A0 00 00 00"}
};

void KILN_CALL observe_control(KilnRegisters* regs, void* user) {
    if (!initialized || !regs || !pending_panel.generation) return;
    auto kind = static_cast<const ControlSite*>(user)->kind;
    unsigned index = static_cast<unsigned>(kind);
    uintptr_t address = regs->r14;
    if (kind == Control::stats) address = regs->rax;
    if (kind == Control::hints) address = regs->rbp ? regs->rbp+0x18 : 0;
    MapPanel c{};
    bool ok = address && !clip_hooks->read(address,&c,sizeof c) &&
              std::isfinite(c.x) && std::isfinite(c.y) && c.w > 0 && c.h > 0 &&
              std::isfinite(c.w) && std::isfinite(c.h);
    if (ok && (kind == Control::filter || kind == Control::locator)) {
        float expansion{};
        const auto& lane = kind == Control::filter ? regs->xmm15 : regs->xmm10;
        std::memcpy(&expansion,lane.bytes,sizeof expansion);
        if ((regs->r12 & 0xff) || expansion != 0.f) pending_panel.foreground = Foreground::moving_control;
        // The game pads these two rectangles by 30 UI units on each side.
        c.x -= 30; c.y -= 30; c.w += 60; c.h += 60;
    }
    // Multiple observations for one group are ambiguous. Fail closed for this pass.
    if (!ok || (pending_panel.seen & (1u<<index))) c = {};
    pending_panel.controls[index] = c;
    pending_panel.seen |= 1u<<index;
}

enum class LayerSite { marker_context, fade_branch, fade_color };
struct ForegroundSite { LayerSite kind; uintptr_t rva; const char* signature; };
ForegroundSite foreground_sites[] = {
    {LayerSite::marker_context, 0xc3c198, "45 84 F6 0F 84 D5 01 00 00 45 32 FF"},
    {LayerSite::fade_branch, 0xc3bcc9, "0F 85 78 00 00 00 33 C0 48 C7 44 24 38 01 00 00 00"},
    {LayerSite::fade_color, 0xc3bd3c, "89 85 C0 00 00 00 E8 29 20 E1 FF"}
};

void KILN_CALL observe_foreground(KilnRegisters* regs, void* user) {
    if (!initialized || !pending_panel.generation || !regs) return;
    auto& state = pending_panel.foreground;
    if (state != Foreground::pending && state != Foreground::context_clear &&
        state != Foreground::await_color && state != Foreground::clear) return;
    auto kind = static_cast<const ForegroundSite*>(user)->kind;
    if (kind == LayerSite::marker_context && state == Foreground::pending) {
        // RDI holds the selected hover target. R14B gates the alternate contextual UI.
        state = !regs->rdi && !(regs->r14 & 0xff) ? Foreground::context_clear : Foreground::marker_ui;
    } else if (kind == LayerSite::fade_branch && state == Foreground::context_clear) {
        uint8_t submenu{};
        uintptr_t target{};
        if (!regs->rdi || clip_hooks->read(regs->rdi+0xf8,&submenu,sizeof submenu) ||
            clip_hooks->read(regs->rdi+0x542e8,&target,sizeof target)) state = Foreground::ambiguous;
        else if (submenu || target) state = Foreground::menu;
        else state = (regs->rflags & 0x40) ? Foreground::await_color : Foreground::clear;
    } else if (kind == LayerSite::fade_color && state == Foreground::await_color) {
        state = (regs->rax & 0xff000000u) ? Foreground::fade : Foreground::clear;
    } else state = Foreground::ambiguous;
}

bool checked_mid(const KilnHooksApi* hooks, uintptr_t base, uintptr_t rva, const char* signature,
                 const char* name, KilnMidFn fn, void* user) {
    uintptr_t site{};
    uint32_t hits{}, state{}, unchecked{};
    uint64_t generation{};
    KilnHandle mid{};
    KilnHookOrder order{sizeof(order),0,str(name)};
    return !hooks->scan(str(signature), &site, 1, &hits) && hits == 1 && site == base+rva &&
           !hooks->code_state(site,(std::strlen(signature)+1)/3,&state,&generation) && state == KILN_CODE_ORIGINAL &&
           !hooks->mid2_checked(owner,site,&order,fn,user,&mid,&unchecked) && mid;
}

bool install_panel(const KilnHooksApi* hooks, uintptr_t base) {
    KilnHandle tick{};
    clip_hooks = hooks;
    return hooks->mid2_checked && hooks->read && ui->subscribe_ui_tick && ui->popups &&
           !ui->subscribe_ui_tick(owner,complete_panel,nullptr,&tick) && tick &&
           checked_mid(hooks,base,vignette_rva,vignette_signature,"worst-map/vignette",observe_panel,nullptr);
}

// Kiln serializes calls to each frame subscription. Post copies completed telemetry
// without retaining pointers or holding this mutex while logging.
struct RenderStats {
    unsigned long long frames{}, invalid{}, menu{}, view_error{}, closed{}, open{}, clip{}, pixels{},
        no_frame{}, stale{}, hud{}, screen_error{}, unavailable{}, play{}, frame_skew{}, hud_skew{},
        session_miss{}, busy{}, visits{}, attempts{}, projection{}, clipped{}, draws{}, native_clip{}, fallback{}, synthetic_draws{}, covered{}, no_panel{}, unconfirmed{}, cursor_miss{};
    unsigned long long paired{}, cursor_checks{}, reasons[6]{}, layout_ready{}, layout_missing{}, layout_blocked{}, foreground_missing{}, moving_control{}, marker_ui{}, late_menu{}, fade{}, automatic{}, center_admitted{};
    CursorSample cursor_samples[3]{}; // latest confirmed failure, confirmed success, passive pair
    std::array<MapPanel,4> controls{};
    PixelBounds region{};
    unsigned control_mask{};
    uint64_t layout_frame{}, layout_session{};
    MapPanel observed{};
    KilnMapView last_open{}, valid{};
    KilnUiScreen screen{};
    uint64_t overlay_frame{}, active_session{};
    float width{}, height{}, dpi{};
    double test_x{},test_z{};
    float test_px{},test_py{};
    struct Sample { double x,z; float px,py; int result; };
    Sample samples[3]{};
    unsigned sampled{};
};
RenderStats render_stats, published_stats;
std::mutex stats_mutex;
void render_report() {
    RenderStats d;
    { std::lock_guard lock(stats_mutex); d = published_stats; }
    report("render frames=%llu invalid=%llu menu=%llu view_error=%llu closed=%llu open=%llu missing_clip=%llu missing_pixels=%llu no_frame=%llu stale=%llu hud=%llu screen_error=%llu unavailable=%llu nonplay=%llu frame_skew=%llu hud_skew=%llu session=%llu busy=%llu visits=%llu attempts=%llu projection=%llu clipped=%llu draws=%llu",
        d.frames,d.invalid,d.menu,d.view_error,d.closed,d.open,d.clip,d.pixels,d.no_frame,d.stale,d.hud,d.screen_error,d.unavailable,d.play,d.frame_skew,d.hud_skew,d.session_miss,d.busy,d.visits,d.attempts,d.projection,d.clipped,d.draws);
    report("clip native=%llu fallback=%llu popup_or_capture=%llu synthetic_draws=%llu",d.native_clip,d.fallback,d.covered,d.synthetic_draws);
    report("probe no_panel=%llu unconfirmed=%llu cursor_miss=%llu last panel=%.1f,%.1f %.1fx%.1f",
           d.no_panel,d.unconfirmed,d.cursor_miss,d.observed.x,d.observed.y,d.observed.w,d.observed.h);
    report("cursor pairs=%llu confirmed_checks=%llu invalid_world=%llu invalid_projection=%llu outside_viewport=%llu outside_panel=%llu horizontal=%llu vertical=%llu",
        d.paired,d.cursor_checks,d.reasons[0],d.reasons[1],d.reasons[2],d.reasons[3],d.reasons[4],d.reasons[5]);
    for (const auto& c : d.cursor_samples) {
        if (!c.frame) continue;
        report("cursor sample frame=%llu session=%llu shift=%u issues=0x%x world=%.2f,%.2f projected=%.2f,%.2f pointer=%.2f,%.2f delta=%.2f,%.2f central_px=%.1f,%.1f..%.1f,%.1f viewport_px=%.1f,%.1f..%.1f,%.1f",
               c.frame,c.session,unsigned(c.shift),c.issues,c.wx,c.wz,c.px,c.py,c.mouse_x,c.mouse_y,c.px-c.mouse_x,c.py-c.mouse_y,
               c.clip.left,c.clip.top,c.clip.right,c.clip.bottom,c.viewport.left,c.viewport.top,c.viewport.right,c.viewport.bottom);
    }
    {
        report("automatic=%llu foreground_missing=%llu control_transition=%llu marker_context=%llu late_menu=%llu fade=%llu",
               d.automatic,d.foreground_missing,d.moving_control,d.marker_ui,d.late_menu,d.fade);
        report("center layout_ready=%llu layout_missing=%llu layout_blocked=%llu admitted=%llu frame=%llu session=%llu seen=0x%x region_px=%.1f,%.1f..%.1f,%.1f",
               d.layout_ready,d.layout_missing,d.layout_blocked,d.center_admitted,d.layout_frame,d.layout_session,d.control_mask,d.region.left,d.region.top,d.region.right,d.region.bottom);
        const auto& c=d.controls;
        report("control rectangles in UI units (xywh) stats=%.1f,%.1f,%.1f,%.1f locator=%.1f,%.1f,%.1f,%.1f filter=%.1f,%.1f,%.1f,%.1f hints=%.1f,%.1f,%.1f,%.1f",
               c[0].x,c[0].y,c[0].w,c[0].h,c[1].x,c[1].y,c[1].w,c[1].h,c[2].x,c[2].y,c[2].w,c[2].h,c[3].x,c[3].y,c[3].w,c[3].h);
    }
    auto& v=d.last_open;
    report("last open overlay=%llu map=%llu screen=%llu sessions(map/world)=%llu/%llu flags=%x age=%llu hud(map/screen)=%u/%u play_state=%u; open frame=%llu session=%llu extent=%.0fx%.0f map=%.2f,%.2f %.2fx%.2f clip=%.2f,%.2f %.2fx%.2f world=%.0fx%.0f viewport=%.1f,%.1f %.1fx%.1f ppu=%.3f zoom=%.3f",
        d.overlay_frame,d.last_open.frame,d.screen.frame,d.last_open.session,d.active_session,d.last_open.flags,d.last_open.age_ms,d.last_open.hud_screen,d.screen.hud_screen,d.screen.ui_state,v.frame,v.session,d.width,d.height,v.map_x,v.map_y,v.map_width,v.map_height,v.clip_x,v.clip_y,v.clip_width,v.clip_height,v.world_width,v.world_depth,v.viewport_x,v.viewport_y,v.viewport_width,v.viewport_height,v.pixels_per_unit,v.zoom);
    if (v.frame) report("open canvas_ui=%.1fx%.1f overlay_dpi=%.3f",v.canvas_width,v.canvas_height,d.dpi);
    if (d.fallback || d.synthetic_draws) report("last visit clip=%.1f,%.1f %.1fx%.1f test world=%.2f,%.2f px=%.2f,%.2f",
        d.valid.clip_x,d.valid.clip_y,d.valid.clip_width,d.valid.clip_height,d.test_x,d.test_z,d.test_px,d.test_py);
    for(unsigned i=0;i<d.sampled;++i) {
        auto s=d.samples[i];
        report("projection sample %u world=%.2f,%.2f pixel=%.2f,%.2f result=%d",i,s.x,s.z,s.px,s.py,s.result);
    }
}

// Admission and telemetry run on the overlay frame. Layout observations contain copied values only.
bool automatic_clip(const KilnUiFrame& f, KilnMapView& v, RenderStats& d) {
    const auto native_view = v;
    std::unique_lock lock(panel_mutex,std::try_to_lock);
    if (!lock || v.hud_screen != KILN_UI_HUD_MAP || completed_panel.frame != v.frame ||
        completed_panel.generation != v.session) { ++d.no_panel; return false; }
    auto panel = completed_panel;
    lock.unlock();
    d.observed = panel.panel;
    if (!map_interior(v,panel.panel)) { ++d.no_panel; return false; }
    auto m = pixel_mapping(v,f.width,f.height);
    float cx=f.width/2, cy=f.height/2;
    auto region = m.bounds(v.clip_x,v.clip_y,v.clip_width,v.clip_height);
    if (native_view.flags & KILN_MAP_VIEW_CLIP) {
        auto n=m.bounds(native_view.clip_x,native_view.clip_y,native_view.clip_width,native_view.clip_height);
        region = n.valid() ? PixelBounds{std::max(region.left,n.left),std::max(region.top,n.top),
                                         std::min(region.right,n.right),std::min(region.bottom,n.bottom)} : PixelBounds{};
    }
    d.control_mask = panel.seen; d.controls = panel.controls;
    d.layout_frame = v.frame; d.layout_session = v.session;
    d.region = center_region(region,cx,cy,m,panel.controls);
    if (panel.seen != 15 || std::any_of(panel.controls.begin(), panel.controls.end(),
                                         [](MapPanel c){ return !(c.w>0 && c.h>0); })) { ++d.layout_missing; return false; }
    if (!d.region.contains(cx,cy,20)) { ++d.layout_blocked; return false; }
    ++d.layout_ready;
    if (!layout_installed) { ++d.foreground_missing; return false; }
    switch (panel.foreground) {
    case Foreground::clear: break;
    case Foreground::moving_control: ++d.moving_control; return false;
    case Foreground::marker_ui: ++d.marker_ui; return false;
    case Foreground::menu: ++d.late_menu; return false;
    case Foreground::fade: ++d.fade; return false;
    default: ++d.foreground_missing; return false;
    }
    // Keep a pixel of clearance for the antialiased edge of an outline.
    v.clip_x = (d.region.left+1-m.x_offset)/m.x_scale;
    v.clip_y = (d.region.top+1-m.y_offset)/m.y_scale;
    v.clip_width = (d.region.right-d.region.left-2)/m.x_scale;
    v.clip_height = (d.region.bottom-d.region.top-2)/m.y_scale;
    ++d.automatic;
    return true;
}

bool qualify_probe(const KilnUiFrame& f, KilnMapView& v, RenderStats& d) {
    auto m = pixel_mapping(v,f.width,f.height);
    KilnUiPointer pointer{sizeof(pointer)};
    if (!ui->pointer || !ui->key_mods || !ui->pointer(&pointer) ||
        pointer.flags != KILN_UI_POINTER_VALID || pointer.held ||
        !std::isfinite(pointer.x) || !std::isfinite(pointer.y)) { ++d.unconfirmed; return false; }
    bool shift = (ui->key_mods() & KILN_UI_MOD_SHIFT) != 0;
    CursorSample c{};
    bool has_cursor = v.flags & KILN_MAP_VIEW_CURSOR;
    if (has_cursor) {
        c=compare_cursor(v,m,pointer.x,pointer.y,shift);
        ++d.paired;
        d.cursor_samples[shift ? unsigned(!c.issues) : 2] = c;
        if (shift) {
            ++d.cursor_checks;
            if (c.issues) ++d.cursor_miss;
            for (unsigned i=0;i<6;++i) if (c.issues & (1u<<i)) ++d.reasons[i];
        }
    }
    if (!shift) { ++d.unconfirmed; return false; }
    if (center_test) {
        if (!m.viewport.contains(pointer.x,pointer.y) || !center_patch(v,m,d.region,f.width/2,f.height/2)) return false;
        ++d.center_admitted;
    } else {
        if (!has_cursor) { ++d.unconfirmed; return false; }
        if (c.issues) return false;
        float ux=(c.px-m.x_offset)/m.x_scale, uy=(c.py-m.y_offset)/m.y_scale;
        float rx=20/m.x_scale, ry=20/m.y_scale;
        float right=std::min(v.clip_x+v.clip_width,ux+rx);
        float bottom=std::min(v.clip_y+v.clip_height,uy+ry);
        v.clip_x=std::max(v.clip_x,ux-rx); v.clip_y=std::max(v.clip_y,uy-ry);
        v.clip_width=right-v.clip_x; v.clip_height=bottom-v.clip_y;
        ++d.fallback;
    }
    return true;
}

void KILN_CALL frame(const KilnUiFrame* f, void*) {
    auto& d = render_stats;
    ++d.frames;
    struct Publish {
        ~Publish() {
            std::unique_lock lock(stats_mutex,std::try_to_lock);
            if(lock) published_stats=render_stats;
        }
    } publish;
    last_drawn.store(0, std::memory_order_relaxed);
    if (!initialized || !f || f->size < sizeof(*f)) { ++d.invalid; return; }
    KilnMapView v{sizeof(v)};
    if (map->view(&v)) { ++d.view_error; return; }
    if (!(v.flags & KILN_MAP_VIEW_OPEN)) { ++d.closed; return; }
    ++d.open;
    d.width=f->width; d.height=f->height; d.dpi=f->dpi_scale;
    KilnUiScreen screen{sizeof(screen)};
    auto screen_result=ui->screen(&screen);
    d.last_open=v; d.screen=screen; d.active_session=session.load(); d.overlay_frame=f->frame;
    if (f->menu_open) { ++d.menu; return; }
    if (v.flags & KILN_MAP_VIEW_CLIP) ++d.native_clip; else ++d.clip;
    if (!v.frame) { ++d.no_frame; return; }
    if (v.age_ms > 250) { ++d.stale; return; }
    if (v.hud_screen != KILN_UI_HUD_MAP && v.hud_screen != KILN_UI_HUD_INGAME_MENU) { ++d.hud; return; }
    if (screen_result) { ++d.screen_error; return; }
    if (!screen.available) { ++d.unavailable; return; }
    if (screen.ui_state != KILN_UI_STATE_PLAY) { ++d.play; return; }
    if (screen.frame != v.frame) { ++d.frame_skew; return; }
    if (screen.hud_screen != v.hud_screen) { ++d.hud_skew; return; }
    if (!v.session || v.session != session.load()) { ++d.session_miss; return; }
    KilnUiPopups panels{sizeof(panels)};
    if (f->capturing || !ui->popups || ui->popups(&panels) || !panels.available ||
        panels.frame != v.frame || panels.flags || panels.count) { ++d.covered; return; }
    if (!drawing_active) return;
    if (indicator) ui->draw_rect(1,1,29,5,0x00ffffff,0,1);
    if (!(v.flags & KILN_MAP_VIEW_PIXELS)) { ++d.pixels; return; }
    if (!automatic_clip(*f,v,d)) return;
    auto diagnostic_view = v;
    bool probe_admitted = clip_probe && qualify_probe(*f,diagnostic_view,d);
    auto result = snapshots.visit(v.session, [&](const Marker* markers, unsigned count) {
        ++d.visits;
        d.valid=v; d.width=f->width; d.height=f->height; d.sampled=0;
        // Seed once per direct-map opening at the middle of the usable area.
        // Keep the world position fixed while panning and zooming.
        static uint64_t test_session{};
        static uint64_t test_closed{};
        static double test_x{},test_z{};
        if (synthetic && probe_admitted) {
            const auto& probe = diagnostic_view;
            if (test_session!=v.session || test_closed!=d.closed) {
                test_session=v.session; test_closed=d.closed;
                test_x=(probe.clip_x+.5*probe.clip_width-v.map_x)*v.world_width/v.map_width;
                test_z=(1-(probe.clip_y+.5*probe.clip_height-v.map_y)/v.map_height)*v.world_depth;
            }
            float x{},y{};
            if (project(probe,f->width,f->height,test_x,test_z,x,y)) {
                ui->draw_rect(x-6,y-1,x+6,y+1,0xff40ffff,0,1);
                ui->draw_rect(x-1,y-6,x+1,y+6,0xff40ffff,0,1);
                d.test_x=test_x; d.test_z=test_z; d.test_px=x; d.test_py=y;
                ++d.synthetic_draws;
            }
        }
        unsigned drawn=0;
        for (unsigned i=0;i<count;++i) {
            ++d.attempts;
            float x=NAN,y=NAN;
            auto& pos=markers[i].position;
            bool visible=project(v,f->width,f->height,pos[0],pos[2],x,y);
            bool projected=std::isfinite(x) && std::isfinite(y);
            if(i<3) d.samples[d.sampled++]={pos[0],pos[2],x,y,visible ? 2 : int(projected)};
            if (!projected) { ++d.projection; continue; }
            if (!visible) { ++d.clipped; continue; }
            switch (markers[i].kind) {
            case Kind::farm: ui->draw_rect(x-6,y-6,x+6,y+6,0x79db69ff,1,1); break;
            case Kind::mine: ui->draw_rect(x-7,y-5,x+7,y+5,0x85cfffff,3,1); break;
            case Kind::obelisk: ui->draw_rect(x-7,y-7,x+7,y+7,0xffd348ff,0,0); break;
            case Kind::shrine: ui->draw_rect(x-7,y-7,x+7,y+7,0xffd348ff,7,1); break;
            default: continue;
            }
            ++drawn; ++d.draws;
        }
        last_drawn.store(drawn, std::memory_order_relaxed);
    });
    if (result == Visit::busy) ++d.busy;
    if (result == Visit::session_mismatch) ++d.session_miss;
}

bool check_code(const KilnHooksApi* hooks, uintptr_t base) {
    for (auto a : replication) {
        uintptr_t address{};
        uint32_t count{}, state{};
        uint64_t generation{};
        size_t length = (std::strlen(a.pattern) + 1) / 3;
        if (hooks->scan(str(a.pattern), &address, 1, &count) || count != 1 || address != base + a.rva ||
            hooks->code_state(address, length, &state, &generation) || state != KILN_CODE_ORIGINAL) {
            report("signature refused %s", a.name);
            return false;
        }
        report("signature %s RVA %llx", a.name, (unsigned long long)a.rva);
    }
    uint32_t state{};
    uint64_t generation{};
    // The exact disk image is allowlisted. Check the body between the anchors as well.
    return !hooks->code_state(base + replication[0].rva, 0x319e48 - 0x319680, &state, &generation) &&
           state == KILN_CODE_ORIGINAL;
}
}

extern "C" KILN_EXPORT int KILN_CALL kiln_native_init(const KilnNativeContext* c) {
    if (!c || c->size < sizeof(*c) || c->abi_version != KILN_NATIVE_ABI_VERSION || !c->owner ||
        !c->api || c->api->size < sizeof(KilnApi) || c->api->abi_version != KILN_ABI_VERSION ||
        c->side != KILN_SIDE_CLIENT || c->phase != KILN_NATIVE_PHASE_BOOT) return KILN_NATIVE_INIT_UNSUPPORTED;
    api = c->api;
    owner = c->owner;
    KilnBuildInfo b{sizeof(b)};
    if (!api->build_info || !api->log || !api->service || !api->subscribe_world ||
        !api->subscribe_world_tick || api->build_info(&b)) return KILN_NATIVE_INIT_FAILED;
    report("client %.64s Kiln %.*s native ABI %u root ABI %u", b.exe_sha256, int(b.kiln_version.len),
           b.kiln_version.ptr, c->abi_version, api->abi_version);
    std::string_view runtime(b.kiln_version.ptr, b.kiln_version.len);
    if (runtime.substr(0, runtime.find('+')) != runtime_version || !b.verified ||
        !c->hooks_enabled || !b.hooks_enabled || b.side != KILN_SIDE_CLIENT ||
        std::memcmp(b.exe_sha256, client_hash, sizeof client_hash)) {
        report("disabled: unsupported runtime, client identity or hooks policy");
        return KILN_NATIVE_INIT_UNSUPPORTED;
    }
    world = service<KilnWorldApi>(KILN_WORLD_SERVICE, KILN_WORLD_VERSION);
    map = service<KilnMapApi>(KILN_MAP_SERVICE, KILN_MAP_VERSION);
    ui = service<KilnUiApi>(KILN_UI_SERVICE, KILN_UI_VERSION);
    renderer = service<KilnRenderApi>(KILN_RENDER_SERVICE, KILN_RENDER_VERSION);
    auto caps = service<KilnCapsApi>(KILN_CAPS_SERVICE, KILN_CAPS_VERSION);
    auto hooks = service<KilnHooksApi>(KILN_HOOKS_SERVICE, KILN_HOOKS_VERSION);
    if (!world || !map || !ui || !caps || !hooks || !caps->find || !hooks->scan || !hooks->code_state ||
        !map->view || !ui->screen || !ui->subscribe_frame || !ui->draw_rect || !renderer || !renderer->acquire_frames || !renderer->release ||
        !world->game_program_wrap || !world->game_program_unwrap || !world->game_wrap_info ||
        !world->game_program_find || !world->game_program_contract || !world->game_program_info ||
        !world->game_program_list || !world->game_slice_iterate || !world->game_slice_slot) {
        report("disabled: missing native service ABI");
        return KILN_NATIVE_INIT_UNSUPPORTED;
    }
    for (auto name : {"systems.wraps.client","world.lifecycle","world.stop_drain.client",
                      "map.view","map.view.clip","ui.screens","hooks.code_state"}) {
        KilnCapRow row{sizeof(row)};
        if (caps->find(str(name), &row) || row.state != KILN_CAP_AVAILABLE) {
            report("disabled: missing %s", name);
            return KILN_NATIVE_INIT_UNSUPPORTED;
        }
    }
    if (!check_code(hooks, reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)))) {
        report("disabled: replication code compatibility failed");
        return KILN_NATIVE_INIT_UNSUPPORTED;
    }
    KilnMapView view{sizeof(view)};
    KilnHandle h{};
    if (map->view(&view) || ui->subscribe_frame(owner, frame, nullptr, &h) || !h ||
        api->subscribe_world(owner, lifecycle, nullptr, &h) || !h ||
        api->subscribe_world_tick(owner, client, KILN_TICK_PRE, pre, nullptr, &h) || !h ||
        api->subscribe_world_tick(owner, client, KILN_TICK_POST, post, nullptr, &h) || !h) {
        report("disabled: map view or callback registration failed");
        return KILN_NATIVE_INIT_FAILED;
    }
    char setting[2]{};
    indicator = GetEnvironmentVariableA("WORST_MAP_INDICATOR", setting, sizeof setting) == 1 && setting[0] == '1';
    synthetic = GetEnvironmentVariableA("WORST_MAP_SYNTHETIC", setting, sizeof setting) == 1 && setting[0] == '1';
    center_test = GetEnvironmentVariableA("WORST_MAP_CENTER_TEST", setting, sizeof setting) == 1 && setting[0] == '1';
    synthetic = synthetic || center_test;
    clip_probe = synthetic || (GetEnvironmentVariableA("WORST_MAP_CLIP_PROBE", setting, sizeof setting) == 1 && setting[0] == '1');
    {
        auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
        bool panel = install_panel(hooks,base);
        report("checked map vignette observer %s",panel ? "installed" : "unavailable");
        layout_installed = panel;
        if (panel) {
            for (auto& site : control_sites) {
                bool ok=checked_mid(hooks,base,site.rva,site.signature,"worst-map/map-controls",observe_control,&site);
                layout_installed &= ok;
                report("map control RVA %llx %s",(unsigned long long)site.rva,ok ? "installed" : "unavailable");
            }
            for (auto& site : foreground_sites) {
                bool ok=checked_mid(hooks,base,site.rva,site.signature,"worst-map/foreground",observe_foreground,&site);
                layout_installed &= ok;
                report("foreground RVA %llx %s",(unsigned long long)site.rva,ok ? "installed" : "unavailable");
            }
        }
        report("automatic map clipping %s",layout_installed ? "ready" : "disabled: required observer unavailable");
    }
    initialized.store(true, std::memory_order_release);
    report("initialized; waiting for client world");
    return KILN_NATIVE_INIT_OK;
}

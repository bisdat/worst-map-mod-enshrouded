#include "kiln_native.h"
#include "services/kiln_caps.h"
#include "services/kiln_hooks.h"
#include "services/kiln_ui.h"
#include "services/kiln_world.h"
#include "profile.h"
#include "projection.h"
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
bool indicator{};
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
        report("snapshot step %llu batches %llu dropped %llu rejection %u rows %u candidates %u vanilla %u duplicates %u unsupported %u example %08x invalid %u shown %u last_drawn %u threads %u",
               (unsigned long long)tick->step, (unsigned long long)publications, (unsigned long long)drops,
               s.rejection, s.rows, s.candidates, s.vanilla, s.duplicates, s.unsupported, s.example_type, s.invalid, s.shown, last_drawn.load(), info.threads);
}

// Kiln serializes calls to each frame subscription. Post copies completed telemetry
// without retaining pointers or holding this mutex while logging.
struct RenderStats {
    unsigned long long frames{}, invalid{}, menu{}, view_error{}, closed{}, open{}, clip{}, pixels{},
        no_frame{}, stale{}, hud{}, screen_error{}, unavailable{}, play{}, frame_skew{}, hud_skew{},
        session_miss{}, busy{}, visits{}, attempts{}, projection{}, clipped{}, draws{};
    KilnMapView last_open{}, valid{};
    KilnUiScreen screen{};
    uint64_t overlay_frame{}, active_session{};
    float width{}, height{};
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
    auto& v=d.valid;
    report("last open overlay=%llu map=%llu screen=%llu sessions(map/world)=%llu/%llu flags=%x age=%llu hud(map/screen)=%u/%u play_state=%u; last valid frame=%llu session=%llu extent=%.0fx%.0f map=%.2f,%.2f %.2fx%.2f clip=%.2f,%.2f %.2fx%.2f world=%.0fx%.0f viewport=%.1f,%.1f %.1fx%.1f ppu=%.3f zoom=%.3f",
        d.overlay_frame,d.last_open.frame,d.screen.frame,d.last_open.session,d.active_session,d.last_open.flags,d.last_open.age_ms,d.last_open.hud_screen,d.screen.hud_screen,d.screen.ui_state,v.frame,v.session,d.width,d.height,v.map_x,v.map_y,v.map_width,v.map_height,v.clip_x,v.clip_y,v.clip_width,v.clip_height,v.world_width,v.world_depth,v.viewport_x,v.viewport_y,v.viewport_width,v.viewport_height,v.pixels_per_unit,v.zoom);
    for(unsigned i=0;i<d.sampled;++i) {
        auto s=d.samples[i];
        report("projection sample %u world=%.2f,%.2f pixel=%.2f,%.2f result=%d",i,s.x,s.z,s.px,s.py,s.result);
    }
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
    KilnUiScreen screen{sizeof(screen)};
    auto screen_result=ui->screen(&screen);
    d.last_open=v; d.screen=screen; d.active_session=session.load(); d.overlay_frame=f->frame;
    if (f->menu_open) { ++d.menu; return; }
    if (!(v.flags & KILN_MAP_VIEW_CLIP)) { ++d.clip; return; }
    if (!(v.flags & KILN_MAP_VIEW_PIXELS)) { ++d.pixels; return; }
    if (!v.frame) { ++d.no_frame; return; }
    if (v.age_ms > 250) { ++d.stale; return; }
    if (v.hud_screen != KILN_UI_HUD_MAP && v.hud_screen != KILN_UI_HUD_INGAME_MENU) { ++d.hud; return; }
    if (screen_result) { ++d.screen_error; return; }
    if (!screen.available) { ++d.unavailable; return; }
    if (screen.ui_state != KILN_UI_STATE_PLAY) { ++d.play; return; }
    if (screen.frame != v.frame) { ++d.frame_skew; return; }
    if (screen.hud_screen != v.hud_screen) { ++d.hud_skew; return; }
    auto result = snapshots.visit(v.session, [&](const Marker* markers, unsigned count) {
        ++d.visits;
        d.valid=v; d.width=f->width; d.height=f->height; d.sampled=0;
        if (indicator) ui->draw_rect(16,16,36,24,0x00ffffff,2,1);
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
            ui->draw_rect(x-7,y-7,x+7,y+7,0xffd348ff,markers[i].shrine ? 7.f : 0.f,markers[i].shrine);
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
    initialized.store(true, std::memory_order_release);
    report("initialized; waiting for client world");
    return KILN_NATIVE_INIT_OK;
}

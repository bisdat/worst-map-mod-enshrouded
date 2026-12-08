// Windows offline fixture. Compile this instead of map_key_panel.cpp and link
// main, scan and lang. Only test-owned wrapper storage and callbacks are used.
#include "../src/map_key_panel.cpp"
#include <cassert>

namespace {
using namespace unlock_map_markers;
int depth, closes, sizes;
bool missing;
alignas(16) uint32_t context[4]{};
uint8_t node[0x140]{};

void* Begin(void* raw, const UiText*) {
    ++depth;
    *static_cast<void**>(raw) = context;
    uint8_t* handle = missing ? nullptr : node;
    std::memcpy(static_cast<uint8_t*>(raw) + 8, &handle, sizeof(handle));
    return raw;
}
unsigned opacityPops;
bool faultOnPop;
void PopOpacity(void* ctx) {
    assert(ctx == context);
    ++opacityPops;
    if (faultOnPop) RaiseException(0xe0570001, 0, 0, nullptr);
}
void CheckOpacityPop(bool fault) {
    void* volatile pending = context;
    faultOnPop = fault;
    opacityPops = 0;
    volatile bool caught = false;
    __try {
        PopMinimapOpacity(pending);
    } __except (GetExceptionCode() == 0xe0570001 ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        caught = true;
        PopMinimapOpacity(pending);
    }
    assert(caught == fault && !pending && opacityPops == 1);
}
void End(void*) {
    assert(depth == 1);
    --depth;
    ++closes;
}
void Size(void* handle, uint64_t) {
    assert(handle == node && depth == 1);
    ++sizes;
}
}

namespace {
unsigned freeCalls, registryCalls, ticketCalls, rootCalls, sceneCalls, unregisterCalls;
bool clockAvailable;
uint64_t completed;
KilnResult KILN_CALL FrameSample(KilnRenderGpuFrames* f) {
    assert(f->size == sizeof(*f));
    if (clockAvailable) {
        f->available = 1;
        f->next = 43;
        f->submitted = 42;
        f->completed = completed;
    }
    return KILN_OK;
}

template<class F>
void BindNative(const hdpool::native::Entry& entry, F callback) {
    for (auto& e : map_natives::g_entries) {
        if (e.key == entry.rva) {
            e.found = reinterpret_cast<uint8_t*>(callback);
            return;
        }
    }
    assert(false);
}

int CheckRetirement(bool sceneFirst, uint64_t done, bool available, bool registryFirst) {
#ifdef UMM_KILN_RELEASE
    assert(teardown_trace::Open(L"."));
#endif
    hdpool::State pool{};
    alignas(8) uint8_t root[0x170]{};
    int scene, registry, allocator, newerScene;
    void* oldScene = &scene;
    void* otherScene = &newerScene;
    hdpool::At<void*>(root, 0x160) = &allocator;
    pool.root = root;
    pool.scene = oldScene;
    pool.ticket = 37;
    pool.gpu[0].image.context = 1;
    pool.gpu[0].registry = &registry;
    pool.gpu[0].ui = 5;
    pool.slots[0].valid = true;
    pool.slots[0].lastUse = 42;
    hdpool::g_state = &pool;
    KilnRenderApi render{};
    render.gpu_frames = FrameSample;
    completed = done;
    clockAvailable = false;
    hdpool::g_clock = {1, &render};
    hdpool::g_enabled = true;
    hdpool::g_wanted = true;
    // An existing pool sees no work on a cold clock, then advances on its first sample.
    pool.slots[1].queued = true;
    pool.slots[1].pending = 81;
    hdpool::g_adoptOnTick = true;
    hdpool::Tick(oldScene);
    assert(hdpool::g_adoptOnTick && pool.slots[1].queued && pool.slots[1].pending == 81);
    assert(pool.frame == 0 && pool.lastTick == 0 && pool.uploads == 0);
    clockAvailable = true;
    hdpool::Tick(oldScene);
    assert(pool.frame == 43 && pool.lastTick == 43);
    assert(!hdpool::g_adoptOnTick && !pool.slots[1].queued && pool.slots[1].pending == 0);
    clockAvailable = available;

    BindNative(hdpool::native::freeImage, +[](void*, hdpool::Image*) { ++freeCalls; });
    BindNative(hdpool::native::unregisterImage, +[](void*, uint32_t id) {
        assert(id == 5 && !registryCalls && !freeCalls);
        ++unregisterCalls;
    });
    BindNative(hdpool::native::release, +[](void* allocator, uint32_t* ticket) {
        assert(allocator && *ticket == 37 && freeCalls == 1);
        *ticket = 0;
        ++ticketCalls;
    });
    hdpool::g_rootDestroy = +[](void*) -> uint64_t { ++rootCalls; return 77; };
    hdpool::g_destroy = +[](void**) { ++sceneCalls; };
    hdpool::g_registryDestroy = +[](void*) { ++registryCalls; };

    hdpool::DestroyHook(&otherScene);
    assert(sceneCalls == 1 && !freeCalls && pool.ticket == 37);
    if (registryFirst) {
        hdpool::RegistryDestroyHook(&registry);
        assert(registryCalls == 1 && !pool.gpu[0].registry && !pool.gpu[0].ui && !freeCalls);
    }
    if (sceneFirst) hdpool::DestroyHook(&oldScene);
    assert(hdpool::RootDestroyHook(root) == 77);
    if (!sceneFirst) hdpool::DestroyHook(&oldScene);
    if (!registryFirst) hdpool::RegistryDestroyHook(&registry);
    assert(rootCalls == 1 && sceneCalls == 2 && registryCalls == 1);
    std::printf("%s first, registry %s: last draw 42, available %u, completed %llu, view frees %u, "
                "ticket returns %u, unregisters %u, destructor forwards root/scene/registry %u/%u/%u\n",
                sceneFirst ? "scene" : "root", registryFirst ? "first" : "last", unsigned(available),
                static_cast<unsigned long long>(done), freeCalls, ticketCalls, unregisterCalls,
                rootCalls, sceneCalls, registryCalls);
    const bool idle = available && done >= 42;
    return freeCalls == unsigned(idle) && ticketCalls == unsigned(idle) &&
           unregisterCalls == unsigned(idle && !registryFirst) ? 0 : 1;
}
void CheckRendererStaging() {
    static hdpool::State retained{};
    static unsigned hook, fail, forwards, enters, leaves;
    static bool accepted;
    GreeneyeHost host{};
    host.token = &retained;
    host.keep = +[](const char*, size_t bytes) -> void* {
        assert(bytes == sizeof(retained));
        return &retained;
    };
    host.hook = +[](uint8_t*, void*, size_t, const uint8_t*, size_t) -> void* {
        if (++hook == fail) return nullptr;
        if (hook == 1) return reinterpret_cast<void*>(+[](void*, const void*) { ++forwards; });
        return reinterpret_cast<void*>(+[]() {}); // unused original for non-tick hooks
    };
    host.enter = +[](void* token) { assert(token == &retained); ++enters; return accepted; };
    host.leave = +[]() { ++leaves; };
    greeneye::Host() = &host;
    retained.slots[1].queued = true;
    retained.slots[1].pending = 81;
    for (fail = 1; fail <= 4; ++fail) {
        hook = 0;
        assert(!hdpool::StageHooks(host));
        assert(retained.slots[1].queued && retained.slots[1].pending == 81);
    }
    hook = 0;
    assert(hdpool::StageHooks(host));
    KilnRenderApi render{};
    render.gpu_frames = FrameSample;
    hdpool::g_clock = {1, &render};
    clockAvailable = true;
    // All hooks staged, then rejected. The host never grants this candidate a lease.
    hdpool::TickHook(nullptr, nullptr);
    assert(retained.slots[1].queued && retained.slots[1].pending == 81);
    assert(forwards == 1 && enters == 1 && leaves == 1);
    accepted = true;
    hdpool::TickHook(nullptr, nullptr);
    assert(!retained.slots[1].queued && !retained.slots[1].pending);
    assert(forwards == 2 && enters == 2 && leaves == 2);
    greeneye::Host() = nullptr;
    hdpool::g_clock = {};
    hdpool::g_state = nullptr;
    hdpool::g_enabled = false;
    std::puts("PASS: four renderer hook staging failures, rejected lease preserves queue, active tick adopts once");
}

void CheckChestBoundary() {
    alignas(8) static uint8_t client[0x480910], world[0x3e20], fog[0x30], marker[0xa0];
    static uint8_t pixels[4 * 1024];
    M.clientWorld = 0x480900;
    hdpool::At<uint8_t*>(client, 0x480900) = world;
    hdpool::At<uint8_t*>(world, 0x3df8) = client;
    hdpool::At<uint8_t*>(world, 0x3e10) = fog;
    hdpool::At<float>(fog, 4) = 512;
    hdpool::At<uint32_t>(fog, 8) = hdpool::At<uint32_t>(fog, 12) = 2;
    hdpool::At<uint8_t*>(fog, 0x18) = pixels;
    hdpool::At<uint64_t>(fog, 0x20) = 4;
    hdpool::At<uint32_t>(marker, 0) = kChestMarkerUidPrefix | 1;
    marker[0x35] = 0x12;
    pixels[3 * 1024 + 32] = 64;
    hdpool::At<int32_t>(marker, 0x24) = 248;
    hdpool::At<int32_t>(marker, 0x14) = 256;
    assert(IsMarkerShownForExploredPins(client, marker, kSilverChestTypeHash));
    hdpool::At<int32_t>(marker, 0x14) = 255;
    assert(!IsMarkerShownForExploredPins(client, marker, kSilverChestTypeHash));
    assert(!IsMarkerShownForExploredPins(nullptr, marker, kSilverChestTypeHash));
}
void CheckBaitReplay() {
    alignas(8) static uint8_t global[32];
    static unsigned calls;
    void* ctx = context;
    hdpool::At<void*>(global, 0x18) = ctx;
    g_uiCtx = +[]() -> void* { return global; };
    g_image = +[](void*, void*, const void*) -> uint32_t* { ++calls; static uint32_t id = 81; return &id; };
    catalogue_textures::Guid grass{}, absent{};
    const auto row = static_cast<size_t>(Ore::Grasshoppers);
    std::memcpy(grass.data(), kOreIcons[row], grass.size());
    absent.fill(0xdd);
    catalogue_textures::available = {grass};
    assert(DefaultPresetOn(4, kOreTypeHashBase + row, kBaitCategory));
    catalogue_textures::Guid replay = grass;
    assert(*IconImage(replay.data(), &ctx) == 81);
    replay = absent;
    assert(!IconImage(replay.data(), &ctx));
    ++g_uiPassSerial;
    catalogue_textures::available.clear();
    replay = grass;
    assert(!IconImage(replay.data(), &ctx));
    ++g_uiPassSerial;
    catalogue_textures::available = {grass};
    assert(*IconImage(replay.data(), &ctx) == 81 && calls == 2);
    g_image = nullptr;
    g_uiCtx = nullptr;
}
}

int main(int argc, char** argv) {
#ifdef UMM_KILN_RELEASE
    if (argc == 2 && !std::strcmp(argv[1], "--marker-publication")) {
        const bool ownsMarkers = unlock_map_markers::SetMarkerUnlockPatches(true);
        std::printf("fork marker publication returned %s\n", ownsMarkers ? "true" : "false");
        return ownsMarkers ? 0 : 1;
    }
#endif
    if (argc == 2 && !std::strcmp(argv[1], "--dungeon-minimap")) {
        using namespace unlock_map_markers;
        greeneye::SetDataDir(L".\\");
        assert(halls::Load() && halls::g_dungeonCount == 135);
        static unsigned strips;
        g_drawImage = [](void*, const float* rect, const uint32_t* image, const uint64_t*) {
            assert(*image == 0 && rect[2] > 0 && rect[3] > 0);
            ++strips;
        };
        // Sample the midpoint of each site's longest floor run in the packaged geometry.
        struct Spot { float x, y, z; unsigned length; };
        std::vector<Spot> spots(halls::g_dungeonCount);
        for (uint32_t row = 0; row < halls::g_rows; ++row) {
            for (uint32_t i = halls::g_rowStart[row]; i < halls::g_rowStart[row + 1]; ++i) {
                const unsigned site = halls::g_runDungeon[i];
                const auto& floor = halls::g_runs[i];
                if (site < spots.size() && floor.length > spots[site].length) {
                    spots[site] = {float(floor.x0 + floor.length / 2), float(floor.Y()),
                                   float(halls::g_z0 + row), floor.length};
                }
            }
        }
        for (unsigned site = 0; site < spots.size(); ++site) {
            const Spot& spot = spots[site];
            assert(spot.length > 0);
            if (site >= halls::kHallCount)
                assert(halls::VaultAt(spot.x, spot.y, spot.z) == static_cast<int>(site));
            const int run = halls::NearestRun(spot.x, spot.y, spot.z, true);
            assert(run >= 0 && halls::g_runDungeon[run] == site);
            halls::g_curDungeon = static_cast<int>(site);
            halls::g_gSize = 0;
            strips = 0;
            for (bool skip : {true, false}) {
                SkipDrawsScope pass(skip);
                halls::Draw(node, 0, 0, 200, 200, 100, 100, spot.x, spot.y, spot.z, 2, 2);
                assert(skip ? strips == 0 : strips > 0);
            }
            assert(!halls::MapActive());
        }
        assert(halls::NearestRun(5120, 100, 5120) < 0);
        bool corner = true;
        halls::g_curDungeon = 0;
        assert(halls::ExploredInHall(562, 9002, corner) && corner);
        halls::g_mapDungeon = 0;
        halls::g_mapFloor = 0;
        halls::g_mapLevel = 0;
        halls::g_mapOverworld = false;
        assert(halls::MapActive());
        auto details = halls::MapDetails();
        assert(details && !details->areas.empty() && details->Get(0));
        halls::spin::Enter(562, 165, 9002);
        assert(halls::spin::g_on);
        halls::spin::Leave();
        assert(!halls::spin::g_on);
        std::puts("PASS: minimap geometry at all 135 sites, detailed floor decode and 3D view entry/exit");
        return 0;
    }
    if (argc > 1) {
        const bool pending = !std::strcmp(argv[1], "--pending");
        const bool complete = !std::strcmp(argv[1], "--complete");
        const bool unavailable = !std::strcmp(argv[1], "--unavailable");
        if (!(pending || complete || unavailable) || argc > 4) return 2;
        bool sceneFirst = false, registryFirst = false;
        for (int i = 2; i < argc; ++i) {
            if (!std::strcmp(argv[i], "--scene-first")) sceneFirst = true;
            else if (!std::strcmp(argv[i], "--registry-first")) registryFirst = true;
            else return 2;
        }
        return CheckRetirement(sceneFirst, complete ? 42 : pending ? 41 : 0, !unavailable, registryFirst);
    }
    CheckRendererStaging();
    CheckChestBoundary();
    CheckBaitReplay();
    using namespace unlock_map_markers;
    g_popUiOpacity = PopOpacity;
    CheckOpacityPop(false);
    CheckOpacityPop(true);
    hdpool::State state{};
    hdpool::g_state = &state;
    void* absentRoot = nullptr;
    assert(!hdpool::Allocate(nullptr) && !hdpool::Allocate(&absentRoot));
    assert(!state.scene && !state.ticket && !state.error);
    g_namedWidget = Begin;
    g_endWidget = End;
    const UiText name = MakeUiText("offline");
    for (uint32_t mode : {1u, 1u, 1u, 4u}) {
        context[2] = mode;
        for (bool nullNode : {true, false}) {
            missing = nullNode;
            Widget w{};
            if (BeginUsableNamedWidget(w, name)) {
                assert(!missing && UiDrawPass(w.raw) == (mode == 4));
                Size(w.Handle(), 0);
                g_endWidget(w.raw);
            }
            assert(depth == 0);
        }
        // The real bare-layer entry must skip its setters and replay on a miss.
        missing = true;
        float screen[]{0, 0, 1920, 1080};
        desk::DrawBareLayer(nullptr, screen);
        assert(depth == 0);
    }
    assert(sizes == 4 && closes == 12);
    alignas(16) uint8_t global[0xd8]{};
    static uint8_t ownerA[0x303c9], ownerB[0x303c9];
    void* current = global;
    g_uiRoot = &current;
    auto** owner = reinterpret_cast<uint8_t**>(global + 0xd0);
    *owner = ownerA;
    *reinterpret_cast<void**>(ownerA) = context;
    *reinterpret_cast<void**>(ownerB) = context;
    ownerA[0x303c8] = 1;
    SetTextInputFlag();
    assert(!ClearTextInputFlag() && ownerA[0x303c8] == 1);
    ownerA[0x303c8] = 0;
    SetTextInputFlag();
    assert(ClearTextInputFlag() && !ownerA[0x303c8]);
    SetTextInputFlag();
    *owner = ownerB;
    ownerB[0x303c8] = 1;
    assert(!ClearTextInputFlag() && ownerB[0x303c8] == 1);
    g_padMapChords[0].Set(inp::MakeBinding("Pad:RS+Up"));
    g_padChords[1].Set(inp::MakeBinding("Pad:LS+X"));
    g_mapMenuDrawnTick = GetTickCount64();
    auto filtered = [](WORD buttons) {
        XINPUT_STATE sample{};
        sample.Gamepad.wButtons = buttons;
        sample.Gamepad.sThumbLX = 1234;
        assert(PadFilterState(ERROR_SUCCESS, 0, &sample) == ERROR_SUCCESS);
        return sample.Gamepad;
    };
    constexpr WORD rs = XINPUT_GAMEPAD_RIGHT_THUMB, ls = XINPUT_GAMEPAD_LEFT_THUMB;
    assert(filtered(rs).wButtons == rs);
    assert(filtered(rs | XINPUT_GAMEPAD_DPAD_UP).wButtons == rs);
    assert(filtered(ls | XINPUT_GAMEPAD_X).wButtons == ls);
    assert(filtered(XINPUT_GAMEPAD_X).wButtons == 0); // still down after LS released
    filtered(0);
    assert(filtered(XINPUT_GAMEPAD_X).wButtons == XINPUT_GAMEPAD_X);
    g_padKeyFocus = true;
    assert(filtered(XINPUT_GAMEPAD_B).sThumbLX == 0);
    g_padKeyFocus = false;
    assert(filtered(XINPUT_GAMEPAD_B).wButtons == 0);
    filtered(0);
    auto released = filtered(XINPUT_GAMEPAD_B);
    assert(released.wButtons == XINPUT_GAMEPAD_B && released.sThumbLX == 1234);
    std::puts("PASS: single opacity pop on success and SEH, four-pass widget fixture, empty desk scope, text capture ownership and controller release");
}

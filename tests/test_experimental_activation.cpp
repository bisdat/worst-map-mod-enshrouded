// DLL for the pinned provider's compathost only. Build in place of main and map_key_panel.
// The host runs its own gt_target and never runs the game. Keep the marker bytes
// in a file mapping so a second process can inspect them after on_unload.
#define UMM_ACTIVATION_FIXTURE
#include "../src/map_key_panel.cpp"
#include "../src/experimental_activation.h"
#include <cassert>
#include <fstream>
#include <sstream>
namespace {
using namespace unlock_map_markers;
bool Mode(const wchar_t* name) { return GetFileAttributesW(name) != INVALID_FILE_ATTRIBUTES; }
#include "activation_client_image.inl"
unsigned writes{}, acceptedCalls{};
bool failSecond{}, failFlush{};
uint8_t* scratch;
int (*original)(int,int);
const GreeneyeHost* provider;
hdpool::State* retained{};
struct Checks {
    uint8_t* base;
    kiln_frames::Clock clock{};
    const char* HostFailure() const { return nullptr; }
    bool Executable() const { return !Mode(L"mismatch"); }
    bool Geography() const { return true; }
    bool Textures() const { return true; }
    bool Markers() const { return true; }
    bool Bindings() const { return true; }
    const char* RenderFailure() const { return nullptr; }
};
unsigned Changed() {
    unsigned count = 0;
    for (size_t i=0; i<kNumPatchSites; ++i)
        count += !experimental_markers::sites.Matches(i, kPatchSites[i].originalBytes);
    return count;
}
void Snapshot(const char* event) {
    unsigned owned=0;
    for (size_t i=0; i<kNumPatchSites; ++i) owned += experimental_markers::markers.Owns(i);
    char line[180];
    std::snprintf(line,sizeof(line),"fixture %s changed=%u owned=%u writes=%u queued=%u",
                  event,Changed(),owned,writes,unsigned(hdpool::g_state && hdpool::g_state->slots[1].queued));
    provider->log(line);
}
int Detour(int a, int b) {
    {
        greeneye::Lease lease;
        if (lease) {
            ++acceptedCalls;
            if (Mode(L"full-panel")) {
                // The original scene tick is game code in our data-only copy.
                // Adopt through the real Tick body and omit native forwarding.
                hdpool::Tick(nullptr);
            } else {
                hdpool::TickHook(nullptr,nullptr);
            }
        }
    }
    Snapshot("callback");
    if (Mode(L"reject-replacement")) {
        retained->slots[2].pending=93;
        retained->slots[2].queued=true;
        auto dir=std::filesystem::path(provider->modDir);
        std::ofstream(dir / L"reload").close();
        bool rejected=false;
        for (int i=0; i<100 && !rejected; ++i) {
            Sleep(50);
            provider->poll();
            std::ifstream status(dir / L"hotload.status");
            std::string line;
            std::getline(status,line);
            rejected=line.find("generation 1 stays active")!=std::string::npos;
        }
        assert(rejected);
        greeneye::Lease old;
        assert(old && acceptedCalls==1 && retained->slots[2].queued && retained->slots[2].pending==93);
        assert(!async_io::g_closed && !desk::g_edgeStopping);
        Snapshot("old-after-rejection");
    }
    if (Mode(L"foreign")) {
        experimental_markers::sites.address[2][0] ^= 1;
        assert(!experiment::Prepare()); // report the lost receipt, never overwrite the foreign byte
        assert(!experimental_markers::markers.Owns(2));
        assert(experiment::Prepare());
        Snapshot("foreign");
    }
    if (Mode(L"full-panel") || Mode(L"retire") || Mode(L"reject-replacement")) {
        assert(experiment::Prepare());
        Snapshot("prepare");
    }
    return original(a,b);
}
bool BindFixtureCallback() {
    auto* target=provider->find("8D 04 11 05 DE C0 17 5A 90 90 90 90 C3",nullptr);
    original=reinterpret_cast<decltype(original)>(provider->hook(target,reinterpret_cast<void*>(Detour),12,nullptr,0));
    return original != nullptr;
}
bool StageFullPanel(LogFn log) {
    ResolveLayout(log, clientImage.data(), clientImage.size());
    return InstallMapKeyPanelHook(log) && BindFixtureCallback();
}
bool StagePanel(LogFn) {
    // The four game hook addresses and trampolines are substitutes. StageHooks
    // and the first leased TickHook operate on the real renderer state type.
    GreeneyeHost renderHost=*provider;
    retained=static_cast<hdpool::State*>(provider->keep("wm-fixture.retained.v1",sizeof(hdpool::State)));
    renderHost.keep=+[](const char*,size_t size)->void* { assert(size==sizeof(*retained)); return retained; };
    renderHost.hook=+[](uint8_t*,void*,size_t,const uint8_t*,size_t)->void* {
        return reinterpret_cast<void*>(+[](void*,const void*){});
    };
    if (provider->generation==1) {
        retained->slots[1].queued=true;
        retained->slots[1].pending=81;
    }
    if (!hdpool::StageHooks(renderHost)) return false;
    static KilnRenderApi render{};
    render.gpu_frames=+[](KilnRenderGpuFrames* f)->KilnResult {
        f->available=1; f->next=2; f->submitted=f->completed=1; return KILN_OK;
    };
    hdpool::g_clock={1,&render};
    return BindFixtureCallback() && !Mode(L"fail-panel");
}
}
namespace experimental_markers {
bool RefuseFixtureFlush() { return std::exchange(failFlush,false); }
bool RefuseFixtureWrite(size_t i) { ++writes; return i==1 && failSecond; }
}
bool ActivationFixtureStart(const GreeneyeHost* host) {
    // Use this runtime's actual API 2 table to test the production prefix checks.
    assert(!greeneye::ClientHostFailure(host));
    auto invalid = *host;
    invalid.keep = nullptr;
    assert(greeneye::ClientHostFailure(&invalid));
    invalid = *host;
    invalid.apiVersion = 1;
    assert(greeneye::ClientHostFailure(&invalid));
    invalid = *host;
    invalid.size = offsetof(GreeneyeHost, keep);
    assert(greeneye::ClientHostFailure(&invalid));
    kiln_frames::Clock ignored{};
    KilnGreeneyeBridge bridge{};
    assert(!kiln_frames::ConnectHost(*host, bridge));
    assert(kiln_frames::Render(bridge, ignored)); // official compathost has no render service
    provider=host;
    failSecond=Mode(L"fail-site-2");
    failFlush=Mode(L"fail-flush");
    bool fullPanel=Mode(L"full-panel");
    if (fullPanel && !LoadClientImage()) return false;
    HANDLE file=CreateFileW(L"markers.bin",GENERIC_READ|GENERIC_WRITE|GENERIC_EXECUTE,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,host->generation==1?CREATE_ALWAYS:OPEN_EXISTING,0,nullptr);
    if(file==INVALID_HANDLE_VALUE) return false;
    HANDLE mapping=CreateFileMappingW(file,nullptr,PAGE_EXECUTE_READWRITE,0,0xd50000,nullptr);
    CloseHandle(file);
    if (!mapping) return false;
    scratch=static_cast<uint8_t*>(MapViewOfFile(mapping,FILE_MAP_EXECUTE|FILE_MAP_WRITE,0,0,0));
    CloseHandle(mapping);
    if (!scratch) return false;
    for(size_t i=0;host->generation==1 && i<kNumPatchSites;++i) {
        const auto& spec=kPatchSites[i];
        std::memcpy(scratch+qualification::markerRvas[i],spec.originalBytes,spec.patchSize);
        std::memcpy(scratch+i*128,spec.originalBytes,spec.patchSize);
    }
    // An older Worst Map can leave this marker after a short session. Use
    // the scratch process timestamp, just as the legacy guard does.
    const auto guardPath = std::filesystem::path(host->modDir) / L"untested-build.txt";
    char legacyMarker[64]{};
    if (fullPanel || Mode(L"mismatch")) {
        std::snprintf(legacyMarker, sizeof(legacyMarker), "%08lx running v1.3.60",
                      map_natives::Nt()->FileHeader.TimeDateStamp);
        std::ofstream(guardPath) << legacyMarker << '\n';
    }
    Checks checks{scratch};
    static GreeneyeHost imageHost;
    static KilnRenderApi imageRender{};
    imageRender.gpu_frames=+[](KilnRenderGpuFrames* frame)->KilnResult {
        frame->available=1; frame->next=2; frame->submitted=frame->completed=1; return KILN_OK;
    };
    checks.clock={1,&imageRender};
    imageHost=*host;
    if(fullPanel) imageHost.find=FindInClient;
    bool ok=experiment::Start(&imageHost,checks,fullPanel?StageFullPanel:StagePanel);
    if (fullPanel || Mode(L"mismatch")) {
        std::string line;
        assert(std::getline(std::ifstream(guardPath), line) && line == legacyMarker);
        assert(ok == fullPanel && map_natives::KnownBuild() == fullPanel);
        assert(!map_natives::g_armed);
    }
    if (experimental_markers::sites.address[0]) Snapshot("stage");
    return ok;
}
void ActivationFixtureHot() {
    if (Mode(L"fail-late") || (provider->generation>1 && Mode(L"reject-replacement"))) RaiseException(0xe0570101,0,0,nullptr);
}

#include "../src/main.cpp"

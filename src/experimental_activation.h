// Included only in the separately built teardown experiment.
#pragma once
#include "experimental_markers.h"
#include "async_io.h"
#include "map_natives.h"
#include <atomic>
#include <cstdarg>

namespace experiment {
using namespace unlock_map_markers;
enum class Phase { Dormant, Staged, Ready, Preparing };
inline std::atomic<Phase> phase{Phase::Dormant};
inline std::mutex transition;
inline bool wantMarkers{}, resumeMarkers{};
inline ULONGLONG retryAt{};
inline bool reportedWait{};

inline void Log(const char* fmt, ...) {
    char line[1024];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    greeneye::Host()->log(line);
}

// Called under an accepted lease or from the active predecessor's exclusive resume callback. A staged hook or
// rejected hot factory cannot acquire that lease. Serialize the first caller.
inline bool Accepted() {
    if (phase.load() == Phase::Ready) return true;
    std::lock_guard guard(transition);
    if (phase == Phase::Ready) return true;
    if (phase != Phase::Staged) return false;
    auto now = GetTickCount64();
    if (now < retryAt) return false;
    const bool trace = teardown_trace::Open(greeneye::Host()->modDir);
    if (!trace || (wantMarkers && !experimental_markers::Change(true))) {
        if (!reportedWait) Log("Worst Map: activation waiting for %s", trace ? "exclusive marker ownership" : "the teardown trace");
        reportedWait = true;
        retryAt = now + 1000;
        return false;
    }
    map_natives::AcceptedCrashGuard();
    SetWorldMapPatchedAtLoad(wantMarkers);
    phase = Phase::Ready;
    Log("Worst Map teardown experiment active; marker edits %s", wantMarkers ? "installed" : "disabled by configuration");
    return true;
}

inline bool SetMarkers(bool on) {
    std::lock_guard guard(transition);
    if (phase != Phase::Ready || !experimental_markers::Change(on)) return false;
    wantMarkers = on;
    return true;
}

inline bool Prepare() {
    std::lock_guard guard(transition);
    if (phase == Phase::Preparing) return true;
    if (phase != Phase::Ready && phase != Phase::Staged) return false;
    resumeMarkers = wantMarkers;
    if (experimental_markers::HasReceipts() && !experimental_markers::Change(false)) return false;
    phase = Phase::Preparing;
    PrepareMapKeyPanelForReload();
    async_io::Stop();
    return true;
}

inline void Resume() {
    if (phase != Phase::Preparing) return;
    async_io::ResumeAfterRejectedReload();
    ResumeMapKeyPanelAfterFailedReload();
    wantMarkers = resumeMarkers;
    retryAt = 0;
    phase = Phase::Staged;
    // Kiln calls resume under its exclusive gate. Restore before allowing
    // ordinary callbacks; if code is busy the next active lease retries.
    Accepted();
}

template<class Panel>
bool Stage(const GreeneyeHost* host, uint8_t* image, Panel&& panel, bool modded) {
    if (!host->token || !host->keep || !host->leave || !host->redirectCall) return false;
    greeneye::UseHost(host);
    greeneye::SetDataDir(host->modDir);
    experimental_markers::Bind(image);
    auto* kept = static_cast<KeptState*>(host->keep("bisdat.worst-map.experiment.fog.v1", sizeof(KeptState)));
    if (!kept) return false;
    UseKeptState(kept);
    wantMarkers = modded;
    if (!panel(&Log)) return false;
    greeneye::AcceptedCallback() = &Accepted;
    phase = Phase::Staged;
    return true;
}

template<class Checks, class Panel>
bool Start(const GreeneyeHost* host, Checks& checks, Panel&& panel) {
    if (!teardown_trace::OptedIn()) {
        host->log("Worst Map teardown experiment declined: opt-in is absent");
        return false;
    }
    if (const char* failure = qualification::TargetFailure(checks)) {
        host->log(failure);
        return false;
    }
    greeneye::SetDataDir(host->modDir);
    UseExperimentalFrameClock(checks.clock);
    if (!Stage(host, checks.base, panel, !VanillaWorldMapInConfig())) {
        host->log("Worst Map teardown experiment declined: panel staging failed");
        return false;
    }
    host->log("Worst Map teardown experiment staged; waiting for an accepted callback");
    return true;
}
}

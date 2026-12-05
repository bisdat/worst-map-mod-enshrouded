#pragma once
#include "marker_transaction.h"
#include "qualification.h"
#include <tlhelp32.h>
#include <mutex>
#include <vector>

namespace experimental_markers {
using namespace unlock_map_markers;
#ifdef UMM_ACTIVATION_FIXTURE
bool RefuseFixtureWrite(size_t index);
bool RefuseFixtureFlush();
#endif
struct Sites {
    uint8_t* address[kNumPatchSites]{};
    bool Matches(size_t i, const uint8_t* bytes) const {
        return std::memcmp(address[i], bytes, kPatchSites[i].patchSize) == 0;
    }
    bool Write(size_t i, const uint8_t* bytes) {
#ifdef UMM_ACTIVATION_FIXTURE
        if (RefuseFixtureWrite(i)) return false;
#endif
        std::memcpy(address[i], bytes, kPatchSites[i].patchSize);
        return true; // the whole batch has already acquired writable pages
    }
};

inline MarkerTransaction markers;
inline std::mutex lock;
inline Sites sites;
inline void Bind(uint8_t* image) {
    for (size_t i = 0; i < kNumPatchSites; ++i)
        sites.address[i] = image + qualification::markerRvas[i];
}

inline bool HasReceipts() {
    for (size_t i = 0; i < kNumPatchSites; ++i) if (markers.Owns(i)) return true;
    return false;
}

struct Thread {
    HANDLE handle;
    bool suspended{};
};
inline bool Change(bool on) {
    std::lock_guard guard(lock);
    if (!sites.address[0]) return false;
    // Adapt the fork's thread exclusion for multi-instruction marker changes.
    // Collect handles first. No heap allocation or logging while suspended.
    using QueryThread = LONG (NTAPI*)(HANDLE, ULONG, void*, ULONG, ULONG*);
    const auto query = reinterpret_cast<QueryThread>(
        GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationThread"));
    std::vector<Thread> threads;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return false;
    THREADENTRY32 entry{sizeof(entry)};
    bool clear = true;
    for (BOOL more = Thread32First(snapshot, &entry); more; more = Thread32Next(snapshot, &entry)) {
        if (entry.th32OwnerProcessID != GetCurrentProcessId() || entry.th32ThreadID == GetCurrentThreadId()) continue;
        HANDLE handle = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT |
                                   THREAD_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ThreadID);
        if (!handle) {
            if (GetLastError() == ERROR_INVALID_PARAMETER) continue; // exited since snapshot
            clear = false;
            break;
        }
        threads.push_back({handle});
    }
    clear = clear && GetLastError() == ERROR_NO_MORE_FILES;
    CloseHandle(snapshot);
    if (clear) for (auto& thread : threads)
        thread.suspended = SuspendThread(thread.handle) != DWORD(-1);
    for (auto& thread : threads) {
        if (!clear) break;
        if (!thread.suspended) {
            DWORD code{};
            clear = GetExitCodeThread(thread.handle, &code) && code != STILL_ACTIVE;
            continue;
        }
        // Like dev.32.20 WriteStaged, avoid waiting for context on a Wine
        // thread that cannot start until its suspended creator runs.
        struct { LONG status; void* teb; void* id[2]; uintptr_t affinity; LONG priority, base; } info{};
        if (query && query(thread.handle, 0, &info, sizeof(info), nullptr) >= 0 && !info.teb) continue;
        CONTEXT ctx{};
        ctx.ContextFlags = CONTEXT_CONTROL;
        clear = thread.suspended && GetThreadContext(thread.handle, &ctx);
        for (size_t i = 0; clear && i < kNumPatchSites; ++i) {
            const auto at = reinterpret_cast<uintptr_t>(sites.address[i]);
            if (ctx.Rip >= at - 0x900 && ctx.Rip < at + kPatchSites[i].patchSize) clear = false;
        }
    }
    DWORD protection[kNumPatchSites]{};
    size_t prepared = 0;
    while (clear && prepared < kNumPatchSites) {
        clear = VirtualProtect(sites.address[prepared], kPatchSites[prepared].patchSize,
                               PAGE_EXECUTE_READWRITE, &protection[prepared]) != FALSE;
        if (clear) ++prepared;
    }
    const auto before = markers;
    std::array<std::array<uint8_t, sizeof(kSite2Replacement)>, kNumPatchSites> saved{};
    if (clear) for (size_t i = 0; i < kNumPatchSites; ++i)
        std::memcpy(saved[i].data(), sites.address[i], kPatchSites[i].patchSize);
    bool done = clear && (on ? markers.Install(sites) : markers.Retire(sites));
    auto flush = [&] {
        bool ok = true;
        for (size_t i = 0; i < prepared; ++i)
            if (!FlushInstructionCache(GetCurrentProcess(), sites.address[i], kPatchSites[i].patchSize)) ok = false;
#ifdef UMM_ACTIVATION_FIXTURE
        if (RefuseFixtureFlush()) ok = false;
#endif
        return ok;
    };
    auto restoreProtection = [&] {
        bool ok = true;
        for (size_t i = prepared; i-- > 0;) { // two sites can share a page
            DWORD unused;
            if (!VirtualProtect(sites.address[i], kPatchSites[i].patchSize, protection[i], &unused)) ok = false;
        }
        return ok;
    };
    const bool flushed = flush();
    const bool protectedAgain = restoreProtection();
    if (clear && (!flushed || !protectedAgain)) {
        // A native finalization failure is part of this same batch. Undo
        // only our changes while all checked threads are still suspended.
        for (size_t i = 0; i < kNumPatchSites; ++i) {
            if (sites.Matches(i, saved[i].data())) continue;
            const auto& site = kPatchSites[i];
            DWORD unused;
            if (sites.Matches(i, on ? site.replacementBytes : site.originalBytes) &&
                VirtualProtect(sites.address[i], site.patchSize, PAGE_EXECUTE_READWRITE, &unused)) {
                std::memcpy(sites.address[i], saved[i].data(), site.patchSize);
                markers.RestoreReceipt(i, before.Owns(i));
            }
        }
        flush();
        restoreProtection();
        done = false;
    }
    for (auto& thread : threads) {
        if (thread.suspended) ResumeThread(thread.handle);
        CloseHandle(thread.handle);
    }
    return done;
}
}

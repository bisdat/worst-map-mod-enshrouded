// Optional diagnostic trace. A zero sequence is an incomplete record.
// A bounded file mapping leaves completed records with the OS if the client crashes.
#pragma once
#include <windows.h>
#include <atomic>
#include <filesystem>
#include <cstring>
#include <string>
#include <cstdint>

namespace teardown_trace {
enum Op : uint32_t { Scene = 1, Root, Registry, Unregister, DropView, ReturnTicket, Forward, Returned };
struct Record {
    LONG sequence;
    uint32_t invocation, op, thread;
    uint64_t object, registry, image, ui, ticket, lastUse, next, completed;
    uint32_t available, registered;
};
static_assert(sizeof(Record) == 88);
constexpr LONG capacity = 16384;
struct File {
    char magic[8];
    uint32_t size, limit;
    LONG next, dropped, invocation, reserved;
    Record records[capacity];
};
inline std::atomic<File*> file{};
inline bool Open(const wchar_t* directory) {
    if (file) return true;
    if (!directory) return false;
    auto path = std::filesystem::path(directory) /
        (L"worst-map-teardown-" + std::to_wstring(GetCurrentProcessId()) + L"-" +
         std::to_wstring(GetTickCount64()) + L".bin");
    HANDLE handle = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ,
                                nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return false;
    HANDLE mapping = CreateFileMappingW(handle, nullptr, PAGE_READWRITE, 0, sizeof(File), nullptr);
    CloseHandle(handle);
    if (!mapping) return false;
    auto* view = static_cast<File*>(MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, sizeof(File)));
    CloseHandle(mapping);
    if (!view) return false;
    std::memcpy(view->magic, "WMTRACE1", 8);
    view->size = sizeof(Record);
    view->limit = capacity;
    file = view; // mapped for the process lifetime, including original destructor forwarding
    return true;
}
inline void OpenIfRequested(const wchar_t* directory, void (*log)(const char*)) noexcept {
    try {
        auto marker = std::filesystem::path(directory) / L"teardown-trace.enable";
        DWORD attributes = GetFileAttributesW(marker.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY)) return;
        if (Open(directory)) return;
    } catch (...) {
        // Diagnostic file errors must not affect map activation.
    }
    log("Worst Map: optional teardown trace could not be opened");
}
inline uint32_t Invocation() {
    auto* trace = file.load();
    return trace ? InterlockedIncrement(&trace->invocation) : 0;
}
inline void Write(uint32_t invocation, Op op, uint64_t object = 0, uint64_t registry = 0,
                  uint64_t image = 0, uint64_t ui = 0, uint64_t ticket = 0, uint64_t lastUse = 0,
                  uint64_t next = 0, uint64_t completed = 0, bool available = false, uint32_t registered = 0) {
    if (!invocation) return;
    auto* trace = file.load();
    if (!trace) return;
    const LONG index = InterlockedIncrement(&trace->next) - 1;
    if (index < 0 || index >= capacity) {
        InterlockedExchange(&trace->dropped, 1);
        return;
    }
    auto& r = trace->records[index];
    r = {0, invocation, op, GetCurrentThreadId(), object, registry, image, ui, ticket,
         lastUse, next, completed, uint32_t(available), registered};
    InterlockedExchange(&r.sequence, index + 1);
}
}

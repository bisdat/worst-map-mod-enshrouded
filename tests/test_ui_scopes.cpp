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

int main() {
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

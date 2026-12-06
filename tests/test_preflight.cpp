#include "../src/qualification.h"
#include <cassert>
#include <cstdio>

struct Checks {
    int fail, visited = 0;
    bool Next(int stage) {
        assert(visited == stage);
        ++visited;
        return fail != stage;
    }
    const char* HostFailure() { return Next(0) ? nullptr : "Unsupported Kiln"; }
    bool Executable() { return Next(1); }
    bool Geography() { return Next(2); }
    bool Textures() { return Next(3); }
    bool Markers() { return Next(4); }
    const char* RenderFailure() { return Next(6) ? nullptr : "kiln.render unavailable"; }
    bool Bindings() { return Next(5); }
};

int main() {
    uint8_t image[64]{};
    const qualification::Binding binding{"hook", "signature", 8, 16, 2, {0x41, 0x52}};
    struct Reader {
        uint8_t* hit;
        uint8_t* find(const char*, void*) const { return hit; }
        void read(const void* p, void* out, size_t n) const { std::memcpy(out, p, n); }
    } reader{image + binding.anchor};
    std::memcpy(image + binding.entry, binding.original, binding.length);
    assert(qualification::BindingMatches(reader, image, binding));
    image[binding.entry] ^= 1;
    assert(!qualification::BindingMatches(reader, image, binding));
    reader.hit = nullptr;
    assert(!qualification::BindingMatches(reader, image, binding));

    const char* messages[] = {"Unsupported Kiln", "Unsupported executable", "Missing or changed", "Unreadable active",
                              "Marker sites", "Required map", "kiln.render", "Offline target recognised. Activation withheld"};
    for (int fail = 0; fail <= 7; ++fail) {
        Checks checks{fail};
        auto* result = qualification::Inspect(checks);
        assert(!std::strncmp(result, messages[fail], std::strlen(messages[fail])));
        assert(checks.visited == std::min(fail + 1, 7));
    }
    std::puts("PASS: seven injected preflight failures and all-checks-pass publication refusal");
}

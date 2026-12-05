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
    bool Host() { return Next(0); }
    bool Executable() { return Next(1); }
    bool Geography() { return Next(2); }
    bool Textures() { return Next(3); }
    bool Markers() { return Next(4); }
    bool RenderInterface() { return Next(6); }
    bool RenderProvider() { return Next(7); }
    bool Bindings() { return Next(5); }
};

int main() {
    const char* messages[] = {"Unsupported Kiln", "Unsupported executable", "Missing or changed", "Unreadable active",
                              "Marker sites", "Required map", "Kiln bridge", "Unsupported Kiln render provider", "Offline target recognised. Activation withheld"};
    for (int fail = 0; fail <= 8; ++fail) {
        Checks checks{fail};
        auto* result = qualification::Inspect(checks);
        assert(!std::strncmp(result, messages[fail], std::strlen(messages[fail])));
        assert(checks.visited == std::min(fail + 1, 8));
    }
    std::puts("PASS: eight injected preflight failures and all-checks-pass publication refusal");
}

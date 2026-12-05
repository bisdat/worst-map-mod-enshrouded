#include "../src/explored_pins.h"
#include <array>
#include <cassert>
#include <limits>

int main() {
    std::array<uint8_t, 4096> fog{};
    // First column, second row within the south-east tile.
    auto at = [&](int x, int z) { return explored_pins::At(fog.data(), 512, 2, 2, 4, x, z); };
    fog[3 * 1024 + 32] = 63;
    assert(!at(256, 248));
    fog[3 * 1024 + 32] = 64;
    assert(at(256, 248) && at(263, 241));
    assert(!at(255, 248) && !at(256, 249));
    assert(!at(-1, 248) && !at(512, 248) && !at(256, 513) && !at(256, 0));
    assert(!explored_pins::At(nullptr, 512, 2, 2, 4, 256, 248));
    assert(!explored_pins::At(fog.data(), 512, 2, 2, 3, 256, 248));
    assert(!explored_pins::At(fog.data(), std::numeric_limits<float>::quiet_NaN(), 2, 2, 4, 256, 248));
}

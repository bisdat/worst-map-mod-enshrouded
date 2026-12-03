#include "../src/catalogue_textures.h"
#include "../src/ore_deposits.h"
#include <cassert>
#include <iostream>
#include <sstream>

int main(int argc, char** argv) {
    using namespace catalogue_textures;
    using namespace unlock_map_markers;
    assert(argc == 2 && Load(argv[1]));
    static_assert(std::size(kOreIcons) == 261);
    Guid old{0x4f,0xad,0x6e,0x61,0x6f,0x47,0x44,0x43,0x9a,0xbe,0xd1,0x25,0x9b,0x00,0xdb,0x07};
    Guid corrected{0x35,0x0b,0x98,0x1f,0x90,0xa0,0xd8,0x4c,0xb0,0x6c,0x2a,0x76,0x3b,0x6a,0x0b,0x07};
    const auto row = static_cast<size_t>(Ore::Grasshoppers);
    assert(kOreCategory[row] == 8 && !std::strcmp(kOreLabels[row], "Grasshoppers"));
    assert(!std::memcmp(kOreIcons[row], corrected.data(), 16));
    size_t blank = 0;
    for (const auto& icon : kOreIcons) {
        Guid key;
        std::memcpy(key.data(), icon, key.size());
        if (key == Guid{}) ++blank;
        else assert(Has(key));
    }
    assert(blank == 18 && !Has(old));
    PassCache cache;
    unsigned calls = 0, logs = 0;
    uint32_t native = 123;
    Guid replay = corrected;
    auto lookup = [&](uint64_t pass) {
        return cache.Lookup(replay.data(), &native, pass, [&] { ++calls; return &native; },
                            [&](const Guid& key) { assert(key == old); ++logs; });
    };
    assert(*lookup(1) == 123 && *lookup(1) == 123 && calls == 1);
    replay = old;
    assert(!lookup(1) && !lookup(2) && logs == 1 && calls == 1);
    replay = Guid{};
    assert(!lookup(2) && logs == 1 && calls == 1);
    replay = corrected;
    assert(*lookup(2) == 123 && calls == 2);
    int secondContext = 0;
    unsigned attempts = 0, notices = 0;
    auto unavailable = [&](int pass) {
        return cache.Lookup(corrected.data(), &secondContext, pass,
            [&]() -> const uint32_t* { ++attempts; return nullptr; }, [&](const Guid&) { ++notices; });
    };
    assert(!unavailable(3) && !unavailable(4) && attempts == 1 && notices == 1);
    assert(*lookup(5) == native && calls == 3); // new context may resolve again
    // Same GUID as an item or as part 1 is insufficient, even if another valid texture exists.
    std::string bytes(0x90 + 3 * (32 + 8), '\0');
    auto word = [&](size_t at, uint32_t n) { std::memcpy(bytes.data() + at, &n, sizeof(n)); };
    bytes.replace(0, 4, "KFC4");
    word(4, static_cast<uint32_t>(bytes.size()));
    word(0x60, 0x90 - 0x60); word(0x64, 3);
    word(0x68, 0x90 + 96 - 0x68); word(0x6c, 3);
    for (int i = 0; i < 3; ++i) {
        const size_t at = 0x90 + 32 * i;
        const auto& guid = i == 2 ? corrected : old;
        std::memcpy(bytes.data() + at, guid.data(), guid.size());
        word(at + 16, i == 0 ? 0xb5ce8765 : 0xf9e86997);
        word(at + 20, i == 1 ? 1 : 0);
    }
    std::istringstream mixed(bytes);
    assert(ReadIndex(mixed) && Has(corrected) && !Has(old));
    std::istringstream truncated(bytes.substr(0, bytes.size() - 1));
    assert(!ReadIndex(truncated) && !Has(corrected));
    std::cout << "PASS: 243 typed part-0 textures, 18 zero rows, Grasshoppers identity/category, immediate and replay guards\n";
}

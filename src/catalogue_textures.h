#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <vector>

namespace catalogue_textures {
using Guid = std::array<uint8_t, 16>;
inline std::vector<Guid> available;

inline uint32_t Word(const uint8_t* p) {
    uint32_t n;
    std::memcpy(&n, p, sizeof(n));
    return n; // KFC4, little-endian x64
}

// KFC4 resource key/value spans. See Kiln tools/kfc/kfc/archive.py at 8bfea76.
inline bool ReadIndex(std::istream& file) {
    available.clear();
    file.seekg(0, std::ios::end);
    const auto size = file.tellg();
    if (size < 0x90 || size > (128 << 20)) return false;
    file.seekg(0);
    uint8_t header[0x90];
    if (!file.read(reinterpret_cast<char*>(header), sizeof(header)) || std::memcmp(header, "KFC4", 4)) return false;
    const uint64_t keys = 0x60ull + Word(header + 0x60);
    const uint64_t values = 0x68ull + Word(header + 0x68);
    const uint64_t count = Word(header + 0x64);
    const uint64_t end = Word(header + 4);
    if (!count || count != Word(header + 0x6c) || end > static_cast<uint64_t>(size) ||
        keys < sizeof(header) || values < sizeof(header) || keys + count * 32 > end ||
        values + count * 8 > end) return false;
    file.seekg(keys);
    std::vector<Guid> textures;
    uint8_t key[32];
    for (uint64_t i = 0; i < count; ++i) {
        if (!file.read(reinterpret_cast<char*>(key), sizeof(key))) return false;
        if (Word(key + 16) != 0xf9e86997 || Word(key + 20) != 0) continue;
        Guid guid;
        std::memcpy(guid.data(), key, guid.size());
        textures.push_back(guid);
    }
    std::sort(textures.begin(), textures.end());
    available.swap(textures);
    return !available.empty();
}

inline bool Load(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    return ReadIndex(file);
}

inline bool Has(const Guid& key) {
    return key != Guid{} && std::binary_search(available.begin(), available.end(), key);
}

// Logical identity survives replay buffers reusing the same address for different GUIDs.
// Native image IDs are valid only for their UI context and pass.
class PassCache {
    struct Entry { Guid key{}; const void* context{}; uint64_t pass{}; uint32_t id{}; bool valid{}; };
    std::array<Entry, 256> entries{};
    std::set<Guid> missing;
    std::set<Guid> unresolved;
    const void* lastContext{};

public:
    template<class Resolve, class Report>
    const uint32_t* Lookup(const void* bytes, const void* context, uint64_t pass, Resolve resolve, Report report) {
        if (!bytes || !context) return nullptr;
        Guid key;
        std::memcpy(key.data(), bytes, key.size());
        if (key == Guid{}) return nullptr;
        if (context != lastContext) {
            unresolved.clear();
            entries.fill({});
            lastContext = context;
        }
        Entry& e = entries[key.front() ^ key.back()];
        if (e.valid && e.context == context && e.pass == pass && e.key == key) return &e.id;
        if (!Has(key)) {
            if (missing.insert(key).second) report(key);
            return nullptr;
        }
        if (unresolved.count(key)) return nullptr;
        const uint32_t* id = resolve();
        if (!id) {
            unresolved.insert(key);
            if (missing.insert(key).second) report(key);
            return nullptr;
        }
        e = {key, context, pass, *id, true};
        return &e.id;
    }
};
} // namespace catalogue_textures

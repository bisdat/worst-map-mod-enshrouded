#include "../native/snapshot.h"
#include "../native/projection.h"
#include "../native/map_clip.h"
#include <cassert>
#include <limits>
#include <thread>
#include <vector>
using namespace worst_map;

static Row make(unsigned id, Guid type, unsigned visibility, double x = 1) {
    Row row{};
    row.id[0] = uint8_t(id);
    row.id[1] = uint8_t(id >> 8);
    row.type = type;
    row.type_hash = hash(type);
    row.visibility = uint8_t(visibility);
    row.position = {x, 5, 8};
    return row;
}

int main() {
    Snapshots store;
    store.invalidate(1);
    store.begin();
    auto r = store.reserve(18);
    r[0] = r[1] = make(1, shrine, 0);
    r[2] = make(1, obelisk, 0); // same name/position, distinct legitimate type
    r[3] = make(2, obelisk, 0);
    r[4] = make(2, obelisk, 2); // stock row wins
    r[5] = make(3, shrine, 0);
    r[6] = make(3, {}, 1);
    r[6].type_hash = 0xafce0c5f; // already shown by stock rumor path
    r[7] = make(3, shrine, 0, 2); // name reused at another POI
    r[8] = make(4, {}, 0);
    r[8].type_hash = 0x98b2d65d; // locked tower
    r[9] = make(5, {}, 0); // custom or unknown
    r[10] = make(0, shrine, 0);
    r[11] = make(7, shrine, 0, std::numeric_limits<double>::quiet_NaN());
    r[12] = make(8, shrine, 0, std::numeric_limits<double>::infinity());
    r[13] = make(9, shrine, 0);
    r[13].dungeon = true;
    r[14] = make(1, shrine, 3, 10);
    r[15] = make(5, obelisk, 1);
    r[16] = make(5, obelisk, 0);
    r[17] = make(5, {}, 0);
    r[17].type_hash = hash(shrine); // a hash collision cannot admit a type
    auto stats = store.publish(1, 18);
    assert(stats.shown == 3 && stats.vanilla == 4 && stats.invalid == 4 && stats.duplicates == 4);
    assert(stats.unsupported == 3 && !stats.rejection);
    unsigned visited{};
    store.visit(1, [&](auto p, auto n) { assert(n == 3 && p[2].position[0] == 2); ++visited; });
    store.invalidate(2);
    store.visit(1, [&](auto, auto) { assert(false); });
    store.publish(1, 18); // superseded generation cannot republish
    store.visit(2, [&](auto, auto n) { assert(n == 0); ++visited; });
    assert(visited == 2);
    store.begin();
    assert(store.reserve(capacity) && !store.reserve(1));
    assert(store.publish(2, capacity + 1).rejection);
    store.begin();
    assert(!store.reserve(UINT32_MAX) && store.publish(2, UINT32_MAX).rejection);
    store.begin();
    assert(store.publish(2, 1).rejection); // missing slice
    store.begin();
    assert(!store.publish(2, 0).rejection);

    // Four concurrent slice owners per step, concurrent UI polling and repeated
    // invalidation. Every observed nonempty frame must be exactly one whole step.
    std::atomic<bool> done{};
    std::atomic<unsigned> observed{};
    std::thread reader([&] {
        while (!done) store.visit(2, [&](auto p, unsigned n) {
            if (!n) return;
            assert(n == 256);
            for (unsigned i = 1; i < n; ++i) assert(p[i].position[0] == p[0].position[0]);
            ++observed;
        });
    });
    for (unsigned step = 1; step <= 2000; ++step) {
        store.begin();
        std::vector<std::thread> workers;
        for (unsigned j = 0; j < 4; ++j) workers.emplace_back([&, j, step] {
            auto part = store.reserve(64);
            assert(part);
            for (unsigned i = 0; i < 64; ++i) part[i] = make(j*64+i+1, shrine, 0, step);
        });
        for (auto& worker : workers) worker.join();
        assert(store.publish(2, 256).shown == 256);
        if (step % 50 == 0) store.invalidate(2);
    }
    done = true;
    reader.join();
    assert(observed > 0);

    KilnMapView v{};
    v.world_width = v.world_depth = 100;
    v.map_width = v.map_height = v.clip_width = v.clip_height = 100;
    v.viewport_width = 200; v.viewport_height = 200; v.viewport_y = 25;
    v.pixels_per_unit = 2;
    float x, y;
    assert(project(v, 400, 500, 50, 75, x, y) && x == 200 && y == 150);
    v.map_x = -50; v.map_width = 200;
    assert(project(v, 400, 500, 60, 75, x, y) && x == 280);
    assert(!project(v, 400, 500, 10, 75, x, y));
    v.world_width = 0;
    assert(!project(v, 400, 500, 60, 75, x, y));

    KilnMapView interior{};
    interior.world_width = interior.world_depth = 1000;
    interior.viewport_width = interior.canvas_width = 1600;
    interior.viewport_height = interior.canvas_height = 900;
    interior.map_width = 1600; interior.map_height = 900;
    interior.pixels_per_unit = 1;
    assert(!map_interior(interior, {0,0,0,0}));
    assert(!map_interior(interior, {0,0,800,600}));
    assert(!map_interior(interior, {NAN,0,1600,900}));
    assert(!map_interior(interior, {100,0,1600,900}));
    assert(map_interior(interior, {0,0,1600,900}));
    assert(interior.clip_x==640 && interior.clip_y==360);
    assert(interior.clip_width==320 && interior.clip_height==180);
    interior.map_x=900;
    assert(map_interior(interior, {0,0,1600,900}) && interior.clip_width==60);
    interior.map_y=600;
    assert(!map_interior(interior, {0,0,1600,900}));
}

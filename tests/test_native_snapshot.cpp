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

static void live_coordinates() {
    // Geometry from the last alpha.3 OPEN record. The cursor pairs below are
    // constructed independent landmarks because alpha.3 did not log either cursor.
    KilnMapView v{};
    v.map_x=-1990.77f; v.map_y=-2698.77f; v.zoom=.4f;
    v.map_width=v.map_height=4096;
    v.world_width=v.world_depth=10240;
    v.viewport_width=2560; v.viewport_height=1440;
    v.canvas_width=1920; v.canvas_height=1080;
    v.pixels_per_unit=4.f/3;
    assert(map_interior(v,{0,.8f,1920,1080}));
    auto m=pixel_mapping(v,2560,1440);
    v.cursor_x=7376.925f; v.cursor_z=2143.075f;
    auto at=[&](float x,float y){ return compare_cursor(v,m,x,y,true); };
    auto c=at(1280,720);
    assert(c.issues==0 && std::abs(c.px-1280)<.001f && std::abs(c.py-720)<.001f);
    assert(std::abs(c.clip.left-1024)<.001 && std::abs(c.clip.top-577.0667)<.001);
    assert(at(1284,720).issues==disagreement_x && at(1280,716).issues==disagreement_y);
    assert(at(960,540).issues==(disagreement_x|disagreement_y)); // erroneous second UI conversion
    assert(at(3000,720).issues==(disagreement_x|outside_viewport));
    v.cursor_x+=500; // east 500 m = 200 UI units, outside the middle fifth
    assert(at(1546.67f,720).issues==outside_panel);
    v.cursor_x=0;
    assert(at(1280,720).issues==(outside_viewport|outside_panel|disagreement_x));
    v.cursor_x=7376.925f; v.cursor_z+=150;
    assert(at(1280,640).issues==0); // north 150 m = 80 px up
    v.cursor_z=-1; assert(at(1280,720).issues==bad_world);
    v.cursor_z=NAN; assert(at(1280,720).issues==bad_world);
    v.cursor_z=2143.075f; v.map_width=INFINITY; assert(at(1280,720).issues==bad_projection);
    v.map_width=4096; assert(compare_cursor(v,{},1280,720,true).issues==bad_projection);
    v.viewport_x=80; v.viewport_y=45; v.viewport_width=2400; v.viewport_height=1350;
    auto letterbox=pixel_mapping(v,1920,1080);
    assert(compare_cursor(v,letterbox,1020,573.75,true).issues==0);
    assert(letterbox.viewport.left==60 && letterbox.viewport.top==33.75f);

    std::array<MapPanel,4> controls{{{0,0,900,100},{740,200,60,600},{1130,300,280,480},{0,890,1920,190}}};
    auto region=center_region(c.clip,1280,720,m,controls);
    assert(std::abs(region.left-m.x(800))<.001f && std::abs(region.right-m.x(1130))<.001f);
    assert(center_patch(v,m,region,1280,720));
    float px{},py{};
    assert(project(v,2560,1440,v.cursor_x,v.cursor_z,px,py));
    v.map_x+=15; assert(!project(v,2560,1440,v.cursor_x,v.cursor_z,px,py));
    controls[1]={950,500,50,100}; assert(!center_region(c.clip,1280,720,m,controls).valid());
    controls[1]={950,555,20,10}; // center free, glyph patch just touches control at 740
    assert(center_region(c.clip,1280,720,m,controls).contains(1280,720,20));
    controls[1].y=554; assert(!center_region(c.clip,1280,720,m,controls).contains(1280,720,20));
    controls[1]={}; assert(!center_region(c.clip,1280,720,m,controls).valid());
}

static void qualified_pois() {
    Snapshots snapshots;
    snapshots.invalidate(3);
    snapshots.begin();
    auto rows = snapshots.reserve(11);
    Row farm_row = make(1, farm, 0);
    farm_row.id = sunsimmer;
    Row mine_row = make(2, mine, 0);
    mine_row.id = quarry;
    rows[0] = rows[1] = farm_row;
    rows[2] = mine_row; // Legitimate colocated POIs.
    rows[3] = farm_row; rows[3].id = goat_farm;
    rows[4] = rows[3]; rows[4].visibility = 1;
    rows[5] = farm_row; rows[5].id = verdant_pasture;
    rows[6] = rows[5]; rows[6].type = {}; rows[6].type_hash = 0xafce0c5f; rows[6].visibility = 2;
    rows[7] = mine_row; rows[7].id = wetlands_mine; rows[7].dungeon = true;
    rows[8] = mine_row; rows[8].id = goat_farm;
    rows[9] = mine_row; rows[9].type[15] ^= 1;
    rows[10] = mine_row; rows[10].id = wetlands_mine; rows[10].visibility = 3;
    auto stats = snapshots.publish(3,11);
    assert(stats.farms==1 && stats.mines==1 && stats.duplicates==3 && stats.unsupported==2);
    assert(stats.invalid==1 && stats.vanilla==3 && stats.shown==2 && stats.candidates==5);
    snapshots.visit(3,[](auto markers, unsigned count) {
        assert(count==2 && markers[0].kind!=markers[1].kind);
    });
    snapshots.begin();
    auto changed=snapshots.reserve(1);
    *changed=mine_row; changed->id=wetlands_mine;
    auto next=snapshots.publish(3,1);
    assert(next.farms==0 && next.mines==1 && next.shown==1);
}

int main() {
    qualified_pois();
    live_coordinates();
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

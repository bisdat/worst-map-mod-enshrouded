using Kiln;
using WorstMap.Roads;

int checks = 0;
void Check(bool ok, string message)
{
    if (!ok) throw new Exception(message);
    Console.WriteLine($"PASS {++checks}: {message}");
}
var data = File.ReadAllBytes("data/roads.bin");
var grid = new RoadGrid(data);
foreach (var bad in new[] { data[..7], data[..^1], data[..^2], data.Concat(new byte[]{1,0}).ToArray() })
{
    bool rejected = false;
    try { _ = new RoadGrid(bad); } catch (InvalidDataException) { rejected = true; }
    Check(rejected, $"invalid RDS1 length {bad.Length} rejected");
}
var junction = new Tile(16, 4, 11);
Check(junction.Bounds == new MapWorldBounds(2560,2560,3200,3200), "junction bounds");
Check(Tile.Visible(junction.Bounds, 1).Single() == junction, "exact tile edges");
Check(!Tile.Visible(new(-50,10,0,50), 1).Any(), "outside world");
Check(Tile.Visible(new(-50,-50,20,20), 1).Single() == new Tile(16,0,15), "southwest clipped world edge");
Check(Tile.Visible(new(0,0,10240,10240), 1).Count() == 16, "bounded overview");
Check(Tile.Visible(junction.Bounds, .2).All(t => t.Across == 8), "intermediate detail");
Check(new[]{4,8,16}.SelectMany(n => Enumerable.Range(0,n*n).Select(i => new Tile(n,i%n,i/n).Key))
    .Distinct().Count() == 336, "immutable keys unique across levels");
byte[] west = grid.Paint(junction), east = grid.Paint(new(16,5,11));
static byte Alpha(byte[] pixels, int x, int y) => pixels[(y*256+x)*4+3];
Check(west.AsSpan((159*256+246)*4,4).SequenceEqual(new byte[]{240,220,168,230}), "junction straight RGBA");
Check(Alpha(west,246,156) == 136 && Alpha(west,246,96) == 0, "north-up coverage and empty ground");
Check(Alpha(west,255,117) == 81 && Alpha(east,0,117) == 230, "road over the 3200 m seam");
var mod = new RoadsMod();
mod.OnLoad();
var frame = new MapLayerFrame();
var layer = Map.Layer;
Check(layer.Fog == MapFogPlacement.BelowFog, "registered at load below fog before drawing");
((ModConfig<RoadOptions>)Config.Current!).Value.AboveFog = true;
Client.Step();
Check(layer.Fog == MapFogPlacement.AboveFog, "live fog setting");
void WaitForSupply(int count)
{
    Check(SpinWait.SpinUntil(() => { Client.Step(); return layer.Calls.Count == count; }, 3000), "supply " + count);
}
for (int i = 0; i < 50; i++) Map.Draw(frame);
WaitForSupply(1);
Client.Step();
Check(layer.Calls.Count == 1, "duplicate draws coalesced");
foreach (var state in new[]{MapTileResult.Pending,MapTileResult.Drawn})
{
    frame.State = state;
    Map.Draw(frame);
    Thread.Sleep(25);
    Client.Step();
    Check(layer.Calls.Count == 1, $"no work for {state}");
}
frame.State = MapTileResult.Missing;
layer.Next = MapSupplyStatus.Deferred;
Map.Draw(frame);
WaitForSupply(2);
for (int i = 0; i < 50; i++) { Map.Draw(frame); Client.Step(); }
Check(layer.Calls.Count == 2, "deferred supply backs off");
Thread.Sleep(260);
layer.Next = MapSupplyStatus.Accepted;
Map.Draw(frame);
WaitForSupply(3);
Map.Draw(frame);
WaitForSupply(4);
Check(layer.Calls.All(g => g == 1), "missing after eviction or upload failure regenerated");
Map.Draw(frame);
layer.Generation = 2; // Renderer reset before the next draw. Supply must carry the older frame stamp.
WaitForSupply(5);
Check(layer.Calls.Last() == 1, "SDK can reject stale work before next draw");
frame.Generation = 2;
Map.Draw(frame);
frame.Generation = layer.Generation = 3;
Map.Draw(frame);
Thread.Sleep(50);
Client.Step();
Check(layer.Calls.Count == 5, "observed world change discards previous work");
Map.Draw(frame);
WaitForSupply(6);
Check(layer.Calls.Last() == 3, "new world repopulates");
Map.Draw(frame);
mod.OnUnload();
var replacement = new RoadsMod();
replacement.OnLoad();
Client.Step();
Check(layer.Disposed && layer.Calls.Count == 6 && Map.Layer.Calls.Count == 0, "reload isolates old painting");

replacement.OnUnload();
var previous = Map.Layer;
Map.LayersAvailable = false;
var late = new RoadsMod();
late.OnLoad();
Client.Step();
Check(Map.Layer == previous, "unavailable service leaves registration pending");
Map.LayersAvailable = true;
Check(SpinWait.SpinUntil(() => { Client.Step(); return Map.Layer != previous; }, 2500),
    "late service registers without reloading the mod");
var registered = Map.Layer;
Client.Step();
Check(registered == Map.Layer, "late registration happens once");
var roots = Map.Roots;
var settings = ((ModConfig<RoadOptions>)Config.Current!).Value;
Check(registered.Visible && !roots.Visible && !Map.Obelisks.Visible, "existing profiles keep roads only by default");
settings.ShowRoads = false;
settings.ShowShroudRoots = true;
settings.AboveFog = true;
Client.Step();
Check(!registered.Visible && roots.Visible && roots.Fog == MapFogPlacement.AboveFog, "independent visibility and root fog placement");
var rootFrame = new MapLayerFrame { Layer = roots, PixelsPerMetre = 0.5 };
Map.DrawRoots(rootFrame);
Check(rootFrame.Bounds.Count == 0, "no draws before root positions are indexed");
WorldProgress.ShroudRoots.AddRange([new(new(3000, 10, 2900)), new(null), new(new(6000, 0, 9000)), new(new(3100, 25, 2900))]);
WorldProgress.BossesReady = true;
Check(SpinWait.SpinUntil(() => { Client.Step(); Map.DrawRoots(rootFrame); return roots.Calls.Count > 0; }, 2500),
    "late root index supplies the glyph");
Check(rootFrame.Bounds.SequenceEqual([new MapWorldBounds(2983, 2883, 3017, 2917), new(3083, 2883, 3117, 2917)]) &&
    roots.Calls.Count == 1, "visible positioned roots share one glyph centred at each world location");
settings.ShowShroudRoots = false;
settings.ShowRoads = true;
Client.Step();
Check(!roots.Visible && registered.Visible, "switching back to roads only");
settings.ShowRoads = false;
settings.ShowAncientObelisks = true;
Client.Step();
Check(Map.Obelisks.Visible && !roots.Visible && !registered.Visible && Map.Obelisks.Fog == MapFogPlacement.AboveFog,
    "obelisks alone above fog");
var obeliskFrame = new MapLayerFrame { Layer = Map.Obelisks, VisibleWorld = new(2800, 1820, 2830, 1850) };
Map.DrawObelisks(obeliskFrame);
Check(obeliskFrame.Bounds.SequenceEqual([new MapWorldBounds(2805.5, 1827.5, 2822.5, 1844.5)]) &&
    Map.Obelisks.Calls.Count == 1, "gold marker centred on Grassland obelisk, other locations culled");
obeliskFrame.Bounds.Clear();
obeliskFrame.VisibleWorld = new(0, 0, 10240, 10240);
Map.DrawObelisks(obeliskFrame);
Check(obeliskFrame.Bounds.Distinct().Count() == 13, "13 distinct Ancient Obelisk locations");
settings.ShowAncientObelisks = false;
settings.ShowShroudRoots = true;
settings.AboveFog = false;
Client.Step();
Check(!Map.Obelisks.Visible && roots.Visible && Map.Obelisks.Fog == MapFogPlacement.BelowFog, "live disable and fog change");
late.OnUnload();
Check(Map.Obelisks.Disposed, "obelisk layer released on unload");
Check(roots.Disposed, "root layer released on unload");

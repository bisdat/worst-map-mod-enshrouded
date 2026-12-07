using Kiln;

namespace WorstMap.Roads;

public sealed class RoadOptions
{
    [Comment("Draw roads above unexplored fog for the map-layer test.")]
    public bool AboveFog { get; set; }
}

public sealed class RoadsMod : Mod
{
    private RoadGrid grid = null!;
    private MapLayer? layer;
    private ModConfig<RoadOptions> options = null!;
    private sealed class Painting
    {
        internal ulong Generation { get; }
        internal Tile Tile { get; }
        internal byte[] Pixels { get; private set; } = [];
        internal Task Job { get; }

        internal Painting(ulong generation, Tile tile, RoadGrid source)
        {
            Generation = generation;
            Tile = tile;
            Job = Task.Run(() => { Pixels = source.Paint(tile); });
        }
    }
    private Painting? painting;
    private ulong generation;
    private long retryAt;
    private bool refused;

    public override void OnLoad()
    {
        grid = new RoadGrid(Context.Files.ReadAllBytes("data/roads.bin"));
        options = Config.Register<RoadOptions>(ConfigKind.Client);
        layer = Map.AddLayer(new MapLayerOptions("Worst Map Roads") { Fog = Placement }, Draw);
        Client.Tick += Tick;
    }

    private MapFogPlacement Placement => options.Value.AboveFog ? MapFogPlacement.AboveFog : MapFogPlacement.BelowFog;

    // Draw and client tick run on the main thread. Only immutable geometry reaches the pool.
    private void Draw(MapLayerFrame frame)
    {
        if (frame.Generation != generation)
        {
            generation = frame.Generation;
            retryAt = 0;
            refused = false;
        }
        foreach (Tile tile in Tile.Visible(frame.VisibleWorld, frame.PixelsPerMetre))
        {
            if (frame.DrawTile(tile.Key, tile.Bounds) != MapTileResult.Missing ||
                painting != null || refused || Environment.TickCount64 < retryAt) continue;
            painting = new(generation, tile, grid);
        }
    }

    private void Tick(in TickInfo tick)
    {
        if (layer == null) return;
        if (layer.Fog != Placement) layer.Fog = Placement;
        if (painting is not { Job.IsCompleted: true } work) return;
        painting = null;
        if (work.Job.Exception is { } error)
        {
            refused = work.Generation == generation;
            Context.Log.Error(error, "Could not paint a Worst Map road tile.");
            return;
        }
        if (work.Generation != generation) return;
        // Supply also checks the generation if Kiln reset before we saw another draw.
        var result = layer.Supply(work.Generation, work.Tile.Key, Tile.Pixels, Tile.Pixels, work.Pixels);
        if (result.Status == MapSupplyStatus.Deferred)
            retryAt = Environment.TickCount64 + 250;
        else if (!result.Accepted && result.Reason != MapSupplyReason.Stale)
        {
            refused = true;
            Context.Log.Warn($"Road tile {work.Tile.Key} refused ({result.Reason}). Waiting for a new generation.");
        }
    }

    public override void OnUnload()
    {
        Client.Tick -= Tick;
        layer?.Dispose();
        layer = null;
        painting = null;
    }
}

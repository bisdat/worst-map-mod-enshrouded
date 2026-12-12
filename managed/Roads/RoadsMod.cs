using Kiln;

namespace WorstMap.Roads;

public sealed class RoadOptions
{
    [Comment("Show roads on the world map.")]
    public bool ShowRoads { get; set; } = true;

    [Comment("Show shroud root locations, including Elixir Wells.")]
    public bool ShowShroudRoots { get; set; }

    [Comment("Show Ancient Obelisk locations on the map.")]
    public bool ShowAncientObelisks { get; set; }

    [Comment("Draw enabled layers above unexplored fog.")]
    public bool AboveFog { get; set; }
}

public sealed class RoadsMod : Mod
{
    private RoadGrid grid = null!;
    private MapLayer? layer;
    private MapLayer? roots;
    private MapLayer? obelisks;
    private readonly MarkerOverlay obeliskOverlay = ObeliskOverlay.Create();
    private readonly RootOverlay rootOverlay = new();
    private ModConfig<RoadOptions> options = null!;
    private sealed class Painting
    {
        internal ulong Generation { get; }
        internal Tile Tile { get; }
        internal byte[] Pixels { get; private set; } = [];
        internal int RoadPixels { get; private set; }
        internal Task Job { get; }

        internal Painting(ulong generation, Tile tile, RoadGrid source)
        {
            Generation = generation;
            Tile = tile;
            Job = Task.Run(() =>
            {
                Pixels = source.Paint(tile);
                for (int i = 3; i < Pixels.Length; i += 4)
                    if (Pixels[i] != 0) RoadPixels++;
            });
        }
    }
    private Painting? painting;
    private ulong generation;
    private long retryAt;
    private bool refused;

    private long nextRegistrationCheck, nextReport;
    private bool wasOpen, wasMenuTab;
    private long frames, missing, pending, drawn, accepted, deferred;
    private MapWorldBounds lastBounds;
    private ulong lastKey;
    private int roadPixels;
    private string lastSupply = "none";

    private void RegisterWhenReady()
    {
        if (layer != null || Environment.TickCount64 < nextRegistrationCheck) return;
        nextRegistrationCheck = Environment.TickCount64 + 1000;
        if (!Map.LayersAvailable) return;
        layer = Map.AddLayer(new MapLayerOptions("Worst Map Roads") { Fog = Placement, Visible = options.Value.ShowRoads }, Draw);
        roots = Map.AddLayer(new MapLayerOptions("Shroud Roots")
        { Fog = Placement, SortOrder = 1, Visible = options.Value.ShowShroudRoots }, rootOverlay.Markers.Draw);
        obelisks = Map.AddLayer(new MapLayerOptions("Ancient Obelisks")
        { Fog = Placement, SortOrder = 2, Visible = options.Value.ShowAncientObelisks }, obeliskOverlay.Draw);
        Context.Log.Info($"Road layer registered, fog={layer.Fog}.");
    }

    public override void OnLoad()
    {
        grid = new RoadGrid(Context.Files.ReadAllBytes("data/roads.bin"));
        options = Config.Register<RoadOptions>(ConfigKind.Client);
        if (!Map.LayersAvailable)
            Context.Log.Info($"Waiting for map layers at load: {Map.LayersUnavailableReason}");
        RegisterWhenReady();
        Client.Tick += Tick;
    }

    private MapFogPlacement Placement => options.Value.AboveFog ? MapFogPlacement.AboveFog : MapFogPlacement.BelowFog;

    // Draw and client tick run on the main thread. Only immutable geometry reaches the pool.
    private void Draw(MapLayerFrame frame)
    {
        frames++;
        lastBounds = frame.VisibleWorld;
        wasMenuTab = frame.InMenuTab;
        if (frame.Generation != generation)
        {
            generation = frame.Generation;
            retryAt = 0;
            refused = false;
        }
        foreach (Tile tile in Tile.Visible(frame.VisibleWorld, frame.PixelsPerMetre))
        {
            var state = frame.DrawTile(tile.Key, tile.Bounds);
            if (state == MapTileResult.Drawn) { drawn++; continue; }
            if (state == MapTileResult.Pending) { pending++; continue; }
            missing++;
            if (painting != null || refused || Environment.TickCount64 < retryAt) continue;
            painting = new(generation, tile, grid);
        }
    }

    private void Tick(in TickInfo tick)
    {
        RegisterWhenReady();
        bool open = Map.IsOpen;
        long now = Environment.TickCount64;
        if (open != wasOpen || (open && now >= nextReport))
        {
            var stats = layer?.Stats;
            Context.Log.Info($"Road map open={open} registered={layer != null} available={Map.LayersAvailable} " +
                $"reason={Map.LayersUnavailableReason} clip={Map.View?.HasVisibleFrame} fog={layer?.Fog} " +
                $"frames={frames} lastMenuTab={wasMenuTab} generation={generation} bounds={lastBounds} " +
                $"missing={missing} pending={pending} drawn={drawn} accepted={accepted} deferred={deferred} " +
                $"lastSupply={lastSupply} key={lastKey} roadPixels={roadPixels} tiles={stats?.Tiles} uploaded={stats?.Uploaded}");
            wasOpen = open;
            nextReport = now + 5000;
        }
        if (layer == null) return;
        if (roots != null)
        {
            if (roots.Visible != options.Value.ShowShroudRoots) roots.Visible = options.Value.ShowShroudRoots;
            if (roots.Fog != Placement) roots.Fog = Placement;
            if (open && roots.Visible) rootOverlay.LoadPositions(Context);
        }
        if (obelisks != null)
        {
            if (obelisks.Visible != options.Value.ShowAncientObelisks) obelisks.Visible = options.Value.ShowAncientObelisks;
            if (obelisks.Fog != Placement) obelisks.Fog = Placement;
        }
        if (layer.Visible != options.Value.ShowRoads) layer.Visible = options.Value.ShowRoads;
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
        lastKey = work.Tile.Key;
        roadPixels = work.RoadPixels;
        lastSupply = $"{result.Status}/{result.Reason}";
        if (result.Accepted) accepted++;
        if (result.Status == MapSupplyStatus.Deferred)
        {
            deferred++;
            retryAt = Environment.TickCount64 + 250;
        }
        else if (!result.Accepted && result.Reason != MapSupplyReason.Stale)
        {
            refused = true;
            Context.Log.Warn($"Road tile {work.Tile.Key} refused ({result.Reason}). Waiting for a new generation.");
        }
    }

    public override void OnUnload()
    {
        Client.Tick -= Tick;
        obelisks?.Dispose();
        obelisks = null;
        roots?.Dispose();
        roots = null;
        layer?.Dispose();
        layer = null;
        painting = null;
    }
}

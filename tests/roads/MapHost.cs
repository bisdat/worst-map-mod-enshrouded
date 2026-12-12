// Narrow host for exercising the production callbacks without a game or renderer.
namespace Kiln;

public class CommentAttribute(string text) : Attribute { public string Text => text; }
public readonly record struct WorldPosition(double X, double Y, double Z);
public record ShroudRoot(WorldPosition? Position);
public static class Assets { public static bool Available = true; }
public static class WorldProgress
{
    public static bool BossesReady;
    public static List<ShroudRoot> ShroudRoots = [];
}
public enum ConfigKind { Client }
public enum MapFogPlacement { BelowFog, AboveFog }
public enum MapTileResult { Drawn, Pending, Missing }
public enum MapSupplyStatus { Accepted, Deferred, Refused }
public enum MapSupplyReason { None, Busy, Stale }
public record MapSupplyResult(MapSupplyStatus Status, MapSupplyReason Reason)
{
    public bool Accepted => Status == MapSupplyStatus.Accepted;
}
public class ModConfig<T> where T : new() { public T Value { get; } = new(); }
public static class Config
{
    public static object? Current;
    public static ModConfig<T> Register<T>(ConfigKind kind) where T : new()
    {
        var config = new ModConfig<T>();
        Current = config;
        return config;
    }
}
public class ModContext
{
    public ModContext Files => this;
    public ModContext Log => this;
    public byte[] ReadAllBytes(string name) => File.ReadAllBytes(name);
    public void Error(Exception e, string text) => throw new Exception(text, e);
    public void Info(string text) => Console.WriteLine(text);
    public void Warn(string text) => throw new Exception(text);
}
public abstract class Mod
{
    public ModContext Context { get; } = new();
    public abstract void OnLoad();
    public abstract void OnUnload();
}
public readonly record struct MapWorldBounds(double MinX, double MinZ, double MaxX, double MaxZ)
{
    public bool Intersects(MapWorldBounds b) => MinX < b.MaxX && MaxX > b.MinX && MinZ < b.MaxZ && MaxZ > b.MinZ;
    public bool IsValid => MinX < MaxX && MinZ < MaxZ;
}
public record MapLayerOptions(string Name) { public bool Visible { get; init; } = true; public int SortOrder { get; init; } public MapFogPlacement Fog { get; init; } }
public class MapLayerFrame
{
    public ulong Generation { get; set; } = 1;
    public MapWorldBounds VisibleWorld { get; set; } = new(2560, 2560, 3200, 3200);
    public bool InMenuTab => false;
    public double PixelsPerMetre { get; set; } = 1;
    public MapLayer Layer { get; set; } = null!;
    public List<MapWorldBounds> Bounds = [];
    public MapTileResult State = MapTileResult.Missing;
    public MapTileResult DrawTile(ulong key, MapWorldBounds bounds) { Bounds.Add(bounds); return State; }
}
public class MapLayer
{
    public MapFogPlacement Fog { get; set; }
    public record Counts(int Tiles,int Uploaded);
    public Counts Stats => new(0,0);
    public bool Visible { get; set; }
    public bool Disposed;
    public List<ulong> Calls = [];
    public ulong Generation = 1;
    public MapSupplyStatus Next = MapSupplyStatus.Accepted;
    public MapSupplyResult Supply(ulong generation, ulong key, int w, int h, byte[] rgba)
    {
        if (Disposed || key == 0 || rgba.Length != w*h*4) throw new InvalidOperationException();
        Calls.Add(generation);
        return generation != Generation ? new(MapSupplyStatus.Refused, MapSupplyReason.Stale) :
            new(Next, Next == MapSupplyStatus.Deferred ? MapSupplyReason.Busy : MapSupplyReason.None);
    }
    public void Dispose() => Disposed = true;
}
public static class Map
{
    public static MapLayer Layer = null!;
    public static MapLayer Obelisks = null!;
    public static Action<MapLayerFrame> DrawObelisks = null!;
    public static MapLayer Roots = null!;
    public static Action<MapLayerFrame> DrawRoots = null!;
    public static bool LayersAvailable = true;
    public static string LayersUnavailableReason => LayersAvailable ? "" : "not ready";
    public static bool IsOpen = true;
    public record ViewState(bool HasVisibleFrame);
    public static ViewState? View => new(true);
    public static Action<MapLayerFrame> Draw = null!;
    public static MapLayer AddLayer(MapLayerOptions options, Action<MapLayerFrame> draw)
    {
        if (options.Name == "Ancient Obelisks")
        {
            DrawObelisks = draw;
            return Obelisks = new() { Fog = options.Fog, Visible = options.Visible };
        }
        if (options.Name == "Shroud Roots")
        {
            DrawRoots = draw;
            return Roots = new() { Fog = options.Fog, Visible = options.Visible };
        }
        Draw = draw;
        return Layer = new() { Fog = options.Fog, Visible = options.Visible };
    }
}
public struct TickInfo;
public delegate void Handler(in TickInfo tick);
public static class Client
{
    public static event Handler? Tick;
    public static void Step() => Tick?.Invoke(new());
}

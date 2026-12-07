// Narrow host for exercising the production callbacks without a game or renderer.
namespace Kiln;

public class CommentAttribute(string text) : Attribute { public string Text => text; }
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
    public bool IsValid => MinX < MaxX && MinZ < MaxZ;
}
public record MapLayerOptions(string Name) { public MapFogPlacement Fog { get; init; } }
public class MapLayerFrame
{
    public ulong Generation { get; set; } = 1;
    public MapWorldBounds VisibleWorld { get; set; } = new(2560, 2560, 3200, 3200);
    public bool InMenuTab => false;
    public double PixelsPerMetre => 1;
    public MapTileResult State = MapTileResult.Missing;
    public MapTileResult DrawTile(ulong key, MapWorldBounds bounds) => State;
}
public class MapLayer
{
    public MapFogPlacement Fog { get; set; }
    public record Counts(int Tiles,int Uploaded);
    public Counts Stats => new(0,0);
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
    public static bool LayersAvailable = true;
    public static string LayersUnavailableReason => LayersAvailable ? "" : "not ready";
    public static bool IsOpen = true;
    public record ViewState(bool HasVisibleFrame);
    public static ViewState? View => new(true);
    public static Action<MapLayerFrame> Draw = null!;
    public static MapLayer AddLayer(MapLayerOptions options, Action<MapLayerFrame> draw)
    {
        Draw = draw;
        return Layer = new() { Fog = options.Fog };
    }
}
public struct TickInfo;
public delegate void Handler(in TickInfo tick);
public static class Client
{
    public static event Handler? Tick;
    public static void Step() => Tick?.Invoke(new());
}

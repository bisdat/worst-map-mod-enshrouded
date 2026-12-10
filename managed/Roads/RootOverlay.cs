using Kiln;

namespace WorstMap.Roads;

internal sealed class RootOverlay
{
    // One immutable glyph is projected at every root. Its transparent corners preserve the map.
    private const int Size = 17;
    private const ulong GlyphKey = 1;
    private static readonly byte[] Glyph = MakeGlyph();
    private WorldPosition[]? positions;
    private long nextRead, nextSupply;
    private ulong generation;

    internal void LoadPositions(ModContext context)
    {
        if (positions != null || Environment.TickCount64 < nextRead) return;
        nextRead = Environment.TickCount64 + 1000;
        if (!Assets.Available || !WorldProgress.BossesReady) return;

        var roots = WorldProgress.ShroudRoots;
        positions = roots.Select(root => root.Position).OfType<WorldPosition>()
            .Where(p => double.IsFinite(p.X) && double.IsFinite(p.Z)).ToArray();
        context.Log.Info($"Shroud root layer located {positions.Length} of {roots.Count} roots.");
    }

    internal void Draw(MapLayerFrame frame)
    {
        if (positions == null || !(frame.PixelsPerMetre > 0)) return;
        if (generation != frame.Generation)
        {
            generation = frame.Generation;
            nextSupply = 0;
        }
        double radius = Size / (2.0 * frame.PixelsPerMetre);
        bool missing = false;
        foreach (var p in positions)
        {
            var bounds = new MapWorldBounds(p.X - radius, p.Z - radius, p.X + radius, p.Z + radius);
            if (bounds.Intersects(frame.VisibleWorld))
                missing |= frame.DrawTile(GlyphKey, bounds) == MapTileResult.Missing;
        }
        if (!missing || Environment.TickCount64 < nextSupply) return;
        var result = frame.Layer.Supply(generation, GlyphKey, Size, Size, Glyph);
        if (!result.Accepted)
            nextSupply = Environment.TickCount64 + (result.Status == MapSupplyStatus.Deferred ? 250 : 1000);
    }

    private static byte[] MakeGlyph()
    {
        var pixels = new byte[Size * Size * 4];
        for (int y = 0; y < Size; y++)
        for (int x = 0; x < Size; x++)
        {
            int distance = Math.Abs(x - Size / 2) + Math.Abs(y - Size / 2);
            if (distance > Size / 2) continue;
            int i = (y * Size + x) * 4;
            bool rim = distance >= Size / 2 - 1;
            pixels[i] = rim ? (byte)53 : (byte)225;
            pixels[i + 1] = rim ? (byte)18 : (byte)132;
            pixels[i + 2] = rim ? (byte)68 : (byte)255;
            pixels[i + 3] = 255;
        }
        return pixels;
    }
}

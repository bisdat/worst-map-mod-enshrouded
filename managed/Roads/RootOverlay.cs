using Kiln;

namespace WorstMap.Roads;

internal sealed class RootOverlay
{
    // One immutable glyph is projected at every root. Its transparent corners preserve the map.
    private const int Size = 17;
    internal MarkerOverlay Markers { get; } = new(Size, MakeGlyph());
    private bool loaded;
    private long nextRead;

    internal void LoadPositions(ModContext context)
    {
        if (loaded || Environment.TickCount64 < nextRead) return;
        nextRead = Environment.TickCount64 + 1000;
        if (!Assets.Available || !WorldProgress.BossesReady) return;

        var roots = WorldProgress.ShroudRoots;
        Markers.Positions = roots.Select(root => root.Position).OfType<WorldPosition>()
            .Where(p => double.IsFinite(p.X) && double.IsFinite(p.Z)).ToArray();
        loaded = true;
        context.Log.Info($"Shroud root layer located {Markers.Positions.Length} of {roots.Count} roots.");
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

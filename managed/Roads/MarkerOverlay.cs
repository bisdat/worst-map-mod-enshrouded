using Kiln;

namespace WorstMap.Roads;

internal sealed class MarkerOverlay(int size, byte[] glyph)
{
    private const ulong GlyphKey = 1;
    internal WorldPosition[] Positions { get; set; } = [];
    private long nextSupply;
    private ulong generation;

    internal void Draw(MapLayerFrame frame)
    {
        if (!(frame.PixelsPerMetre > 0)) return;
        if (generation != frame.Generation)
        {
            generation = frame.Generation;
            nextSupply = 0;
        }
        double radius = size / (2.0 * frame.PixelsPerMetre);
        bool missing = false;
        foreach (var p in Positions)
        {
            var bounds = new MapWorldBounds(p.X - radius, p.Z - radius, p.X + radius, p.Z + radius);
            if (bounds.Intersects(frame.VisibleWorld))
                missing |= frame.DrawTile(GlyphKey, bounds) == MapTileResult.Missing;
        }
        if (!missing || Environment.TickCount64 < nextSupply) return;
        var result = frame.Layer.Supply(generation, GlyphKey, size, size, glyph);
        if (!result.Accepted)
            nextSupply = Environment.TickCount64 + (result.Status == MapSupplyStatus.Deferred ? 250 : 1000);
    }
}

using Kiln;

namespace WorstMap.Roads;

internal static class ObeliskOverlay
{
    private const int Size = 17;

    internal static MarkerOverlay Create() => new(Size, MakeGlyph())
    {
        // Map waypoints in whole metres, checked against the named Ancient Obelisk pins.
        Positions =
        [
            new(2814, 0, 1836), // grassland_obelisk_above_fog_read
            new(4548, 0, 2376), // grassland_obelisk_below_fog_read
            new(3180, 0, 3417), // deepforest_obelisk_above_fog_read
            new(4368, 0, 2994), // deepforest_obelisk_below_fog_read
            new(5302, 0, 2938), // steppes_obelisk_above_fog_read
            new(6635, 0, 3445), // steppes_obelisk_below_fog_read
            new(7609, 0, 2868), // desert_obelisk_above_fog_read
            new(8302, 0, 3307), // desert_obelisk_below_fog_read
            new(7142, 0, 5971), // coldheights_obelisk_above_fog_read
            new(7894, 0, 6905), // coldheights_obelisk_below_fog_read
            new(4992, 0, 5737), // wetlands_obelisk_above_fog_read
            new(3330, 0, 6922), // wetlands_obelisk_below_fog_read
            new(5893, 0, 9666), // ancientlands_obelisk_below_fog_read
        ]
    };

    private static byte[] MakeGlyph()
    {
        var pixels = new byte[Size * Size * 4];
        for (int y = 0; y < Size; y++)
        {
            int halfWidth = y >= 14 ? 5 : Math.Min(y, 3);
            for (int dx = -halfWidth; dx <= halfWidth; dx++)
            {
                int i = (y * Size + Size / 2 + dx) * 4;
                bool rim = Math.Abs(dx) == halfWidth || y == Size - 1 || (y == 14 && Math.Abs(dx) > 3);
                pixels[i] = rim ? (byte)79 : (byte)255;
                pixels[i + 1] = rim ? (byte)50 : (byte)205;
                pixels[i + 2] = rim ? (byte)14 : (byte)85;
                pixels[i + 3] = 255;
            }
        }
        return pixels;
    }
}

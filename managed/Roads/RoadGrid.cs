using System.Buffers.Binary;
using Kiln;

namespace WorstMap.Roads;

// Columns grow east, source rows grow north, image rows grow south.
internal readonly record struct Tile(int Across, int Column, int NorthRow)
{
    internal const int Pixels = 256;
    internal int Size => RoadGrid.World / Across;
    internal ulong Key => (ulong)(Across * 256 + NorthRow * Across + Column + 1);
    internal MapWorldBounds Bounds => new(Column * Size, RoadGrid.World - (NorthRow + 1) * Size,
        (Column + 1) * Size, RoadGrid.World - NorthRow * Size);

    internal static IEnumerable<Tile> Visible(MapWorldBounds view, double pixelsPerMetre)
    {
        if (!view.IsValid) yield break;
        double west = Math.Clamp(view.MinX, 0, RoadGrid.World), east = Math.Clamp(view.MaxX, 0, RoadGrid.World);
        double south = Math.Clamp(view.MinZ, 0, RoadGrid.World), north = Math.Clamp(view.MaxZ, 0, RoadGrid.World);
        if (west >= east || south >= north) yield break;
        for (int n = 16; n >= 4; n /= 2)
        {
            int size = RoadGrid.World / n;
            int left = (int)(west / size), right = (int)Math.Ceiling(east / size);
            int top = (int)((RoadGrid.World - north) / size), end = (int)Math.Ceiling((RoadGrid.World - south) / size);
            if (n > 4 && (size * pixelsPerMetre / Pixels < 0.8 || (end - top) * (right - left) > 40)) continue;
            for (int row = top; row < end; row++)
                for (int col = left; col < right; col++)
                    yield return new(n, col, row);
            yield break;
        }
    }
}

internal sealed class RoadGrid
{
    internal const int World = 10240;
    private const int Cells = World / 2;
    private readonly byte[] kinds = new byte[Cells * Cells];

    internal RoadGrid(ReadOnlySpan<byte> data)
    {
        if (data.Length < 8 || !data[..4].SequenceEqual("RDS1"u8) ||
            BinaryPrimitives.ReadUInt16LittleEndian(data[4..]) != Cells ||
            BinaryPrimitives.ReadUInt16LittleEndian(data[6..]) != 2 || data.Length % 2 != 0)
            throw new InvalidDataException("Invalid roads.bin header or run length.");
        int at = 0;
        for (int i = 8; i < data.Length; i += 2)
        {
            int count = data[i];
            if (count == 0 || count > kinds.Length - at) throw new InvalidDataException("Invalid road run.");
            if (data[i + 1] != 0) kinds.AsSpan(at, count).Fill(data[i + 1]);
            at += count;
        }
        if (at != kinds.Length) throw new InvalidDataException("Incomplete road grid.");
    }

    internal byte[] Paint(Tile tile)
    {
        byte[] pixels = new byte[Tile.Pixels * Tile.Pixels * 4];
        var bounds = tile.Bounds;
        double step = tile.Size / (double)Tile.Pixels;
        for (int v = 0; v < Tile.Pixels; v++)
        {
            double top = bounds.MaxZ - v * step;
            int z0 = (int)((top - step) / 2), z1 = Math.Min(Cells - 1, (int)(top / 2));
            for (int u = 0; u < Tile.Pixels; u++)
            {
                double left = bounds.MinX + u * step;
                if (left + step / 2 < 2700 && top - step / 2 > 7900) continue; // Greeneye Halls mask
                int x0 = (int)(left / 2), x1 = Math.Min(Cells - 1, (int)((left + step) / 2));
                int covered = 0;
                for (int z = z0; z <= z1; z++)
                    for (int x = x0; x <= x1; x++)
                        if (kinds[z * Cells + x] != 0) covered++;
                if (covered == 0) continue;
                float share = (float)covered / ((x1 - x0 + 1) * (z1 - z0 + 1));
                int dest = (v * Tile.Pixels + u) * 4;
                // Greeneye packed 0xffa8dcf0, supplied as straight RGBA8 to Kiln.
                pixels[dest] = 240;
                pixels[dest + 1] = 220;
                pixels[dest + 2] = 168;
                pixels[dest + 3] = (byte)(255 * Math.Min(.9f, .1f + share * 1.3f) + .5f);
            }
        }
        return pixels;
    }
}

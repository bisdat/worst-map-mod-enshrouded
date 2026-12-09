namespace WorstMap;

// Single-type stock rows from the public fork’s kCategory*Rows tables.
internal sealed record StockRow(string Category, string Label, uint Type)
{
    internal static readonly StockRow[] Rows =
    [
        new("Fast Travel", "Ancient Spire", 0xa17072beu),
        new("Fast Travel", "Flame Sanctum", 0x7b4c9e16u),
        new("Fast Travel", "Night Sanctum", 0x6df85109u),
        new("Fast Travel", "Gem Forge", 0xf455a765u),
        new("Fast Travel", "Ancient Obelisk", 0xad6a9d9fu),
        new("Fast Travel", "Fast Travel Point", 0x1095684eu),
        new("Shroud", "Elixir Well / Root", 0xffe5e444u),
        new("Shroud", "Catacombs / Tomb", 0xb824ea45u),
        new("Shroud", "Ancient Vault", 0x549e3dbau),
        new("Shroud", "Shroud Lair", 0x2756cf65u),
        new("Shroud", "Hollow Halls", 0x4ece72ccu),
        new("Shroud", "Hidden Tomb", 0x41a86870u),
        new("World", "Town / Settlement", 0xb5d01766u),
        new("World", "Farmstead", 0x5104e8d1u),
        new("World", "Survivor Camp", 0x6aaf002cu),
        new("World", "Mine / Quarry", 0x689e3a29u),
        new("World", "Cave Passage", 0xdb17bf33u),
        new("World", "Enemy Encampment", 0xa13a918cu),
        new("World", "Balefire Garrison", 0x9f3c320eu),
        new("Quests", "Main Quest", 0xa7cadc08u),
        new("Quests", "Side Quest", 0xc52e92e5u),
        new("Quests", "Lore Rumor (?)", 0x8ba7c122u),
        new("Quests", "Player Grave", 0x1ad8f96eu),
    ];

    internal bool Matches(string query) =>
        Label.Contains(query, StringComparison.OrdinalIgnoreCase) ||
        Category.Contains(query, StringComparison.OrdinalIgnoreCase);
}

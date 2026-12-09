using Kiln;

namespace WorstMap;

public sealed class KilnMapKeyMod : Mod
{
    private UiScreen? screen;
    private KeyBinding? keyboard;
    private KeyBinding? controller;
    private IReadOnlyList<MarkerIconInfo>? catalogue;
    private HashSet<uint> available = [];
    private IDisposable? rules;
    private HashSet<uint> hidden = [];
    private string query = "";
    private string notice = "";

    public override void OnLoad()
    {
        if (!Ui.Available) return;
        screen = Ui.Screen("Worst Map Key", Draw, new UiScreenOptions { Width = 520, Height = 520 });
        keyboard = Register("open", "Shift+F", "Open the Worst Map Key (keyboard)");
        controller = Register("controller", "None", "Open the Worst Map Key (controller)");
    }

    private KeyBinding Register(string id, string key, string label)
    {
        var binding = KeyBindings.Register("worst-map-key." + id, key, Toggle, label);
        binding.Consume = false;
        binding.OnGameScreens = true;
        return binding;
    }

    private void Toggle()
    {
        if (screen == null) return;
        if (screen.IsOpen) screen.Close();
        else if (!Ui.MenuOpen && !Ui.Screens.Current.PopupOpen && !MapMenu.IsOpen &&
                 Map.Available && Map.State is { IsOpen: true, Closing: false })
            screen.Open();
    }

    private void Draw(UiDraw ui)
    {
        ui.TextBox("Search", ref query, "Row or category");
        if (hidden.Count > 0 && ui.ActionButton("Restore all stock filters"))
            Apply([]);

        if (!MapGameMarkers.RulesAvailable || !Capabilities.Is("markers.catalog"))
        {
            ui.Text("Map filters are unavailable on this client.");
            return;
        }
        if (!Markers.Icons.IsReady)
        {
            ui.Text("Waiting for the game's marker catalogue.");
            return;
        }

        var icons = Markers.Icons.All;
        if (!ReferenceEquals(icons, catalogue))
        {
            available = icons.Select(icon => icon.Icon.Id).ToHashSet();
            catalogue = icons;
        }
        bool matched = false;
        string? heading = null;
        foreach (var row in StockRow.Rows)
        {
            if (!row.Matches(query)) continue;
            matched = true;
            if (row.Category != heading)
            {
                heading = row.Category;
                ui.Separator();
                ui.Text(heading);
            }
            if (!available.Contains(row.Type))
            {
                ui.Text(row.Label + " (unavailable)");
                continue;
            }
            bool visible = !hidden.Contains(row.Type);
            if (ui.Toggle(row.Label, ref visible))
            {
                var next = new HashSet<uint>(hidden);
                if (visible) next.Remove(row.Type);
                else next.Add(row.Type);
                Apply(next);
            }
        }
        if (!matched) ui.Text("No matching rows.");
        if (notice.Length > 0) ui.Text(notice);
    }

    private void Apply(HashSet<uint> next)
    {
        if (next.Count == 0)
        {
            rules?.Dispose();
            rules = null;
        }
        else
        {
            if (!MapGameMarkers.RulesAvailable)
            {
                notice = MapGameMarkers.RulesUnavailableReason;
                return;
            }
            try
            {
                var replacement = MapGameMarkers.SetRules(next.Select(type => MapGameMarkerRule.Hide(new MarkerIcon(type))));
                rules?.Dispose(); // Kiln only clears its newest handle.
                rules = replacement;
            }
            catch (KilnUnavailableException ex)
            {
                notice = ex.Message;
                return;
            }
        }
        hidden = next;
        notice = "";
    }

    public override void OnUnload()
    {
        keyboard?.Dispose();
        controller?.Dispose();
        screen?.Dispose();
        rules?.Dispose();
    }
}

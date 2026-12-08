"""Regression for publication, input and optional render boundaries in the maintenance branch."""
from pathlib import Path
import re

src = Path(__file__).resolve().parents[1] / "src"
ui = (src / "map_key_panel.cpp").read_text()
start = (src / "main.cpp").read_text()
pool = (src / "hd_pool.inl").read_text()
halls = (src / "halls.inl").read_text()

# The Kiln release uses an accepted-generation lease. Check the diagnostic build separately.
def diagnostic_lines(source):
    active = [True]
    for line in source.splitlines(keepends=True):
        if line.startswith("#ifdef "):
            active.append(line.split()[1] not in {"UMM_KILN_RELEASE", "UMM_ACTIVATION_FIXTURE"})
        elif line.startswith("#else"):
            active[-1] = not active[-1]
        elif line.startswith("#endif"):
            active.pop()
        elif all(active):
            yield line

start = "".join(diagnostic_lines(start))
assert "qualification::Inspect(checks)" in start
assert "return true;" not in start.split("GREENEYE_MOD_START {")[1]
for call in ("VirtualProtect", "ClaimProcess", "RaiseMapTextureBudget", "ApplyAllPatches",
             "InstallMapKeyPanelHook", "UseKeptState", "host->hook", "host->keep", "async_io::"):
    assert call not in start, call
for call in ("chest_glow::Install(", "chest_glow::UpdateKey(", "chest_glow::DrawMarkers(",
             "vein_surface::Install(", "vein_sight::InstallZoneHook(", "hall_pan::Install("):
    assert call not in ui, call
assert "constexpr bool g_dungeonMaps = false" in ui
assert "constexpr bool g_dungeonMinimap = true" in ui
assert "g_dungeonMinimap && halls::Update(client" in ui
assert "g_dungeonMaps && DrawHdMinimap(" in halls
assert "g_dungeonMaps && x < kCornerMaxX" in halls
for routine in ("TileFor", "HdTexturesReady"):
    assert re.search(r"\b" + routine + r"\([^)]*\) \{\s*if \(!g_dungeonMaps\) return", halls), routine
assert "if (!hdpool::Init())" in ui and "hdpool::Request(" in (src / "roads.inl").read_text()
assert "g_drawWorldMapCanvas(widgetRaw, dummyMapView)" in ui
assert "vein_kRva" not in (src / "map_natives_table.h").read_text()
assert "map_natives::Ensure(" in pool and "CheckCrashGuard(host)" in (src / "map_natives.h").read_text()
assert "IconImage(d.iconRef)" in ui or "DrawIconRectAbs(widget, d.iconRef" in ui
assert "g_drawImage(parentWidgetRaw, rect, IconImage(" not in ui
# A generic hints callback also runs on non-map tabs. The desk and replay
# must receive the live filter callback's mapState after its overlay closes.
hints = (src / "map_hints.inl").read_text()
assert "SafeDeskDraw(" not in hints
assert "g_deskMapState" not in ui and "g_roadsMapState" not in ui
assert re.search(r"g_endLayer\(layer\);\s*(?://[^\n]*\n\s*)*SafeDeskDraw\(mapState\);", ui)
print("PASS: diagnostic publication withheld, excluded hook/worker paths isolated, shared pool, terrain and replay guard retained")

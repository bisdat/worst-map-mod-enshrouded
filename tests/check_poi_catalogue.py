"""Check alpha.5 POIs against a local client's stock KFC. See KILN-AUTOMATIC.md."""
import argparse
import hashlib
from pathlib import Path
import re
import struct
from collections import Counter

from kfc.archive import Kfc
from kfc.blob import Decoder
from kfc.mapmarkers import blob_array, blob_string, Offs
from kfc.refl import TypeDb
from kfc.util import fnv1a32, guid_text


def verify(game):
    exe = game / "enshrouded.exe"
    assert hashlib.sha256(exe.read_bytes()).hexdigest() == "20f1d447dffba3f027295ce8923296305b3ca7cd3db7e582c6030b958c306e9d"
    archive = Kfc.unpatched(game) or Kfc(game)
    types = TypeDb.from_exe(exe)
    decode = Decoder(types).decode
    offset = Offs(types)

    def keys(kind):
        return archive.resources_of_type(fnv1a32(kind.encode()))

    def singleton(kind):
        key, = keys(kind)
        return decode(kind, archive.read(key))

    header = (Path(__file__).resolve().parents[1] / "native/snapshot.h").read_text()
    guids = {name: bytes(int(byte, 16) for byte in data.split(","))
             for name, data in re.findall(r"constexpr Guid (\w+)\{([^}]+)\};", header)}
    places = {guids[name]: (name, category) for name, category in (
        ("sunsimmer", "farm"), ("verdant_pasture", "farm"), ("goat_farm", "farm"),
        ("quarry", "mine"), ("wetlands_mine", "mine"))}
    references = {step["mapMarkerReference"]["value"]
                  for quest in singleton("keen::JournalRegistryResource")["quests"] for step in quest["entries"]}
    registry = singleton("keen::MapMarkerRegistryResource")["mapMarkers"]
    texture = "keen::UiTextureResource"
    icons = {key.guid: blob_string(archive.read(key), offset(texture, "debugName"))
             for key in keys(texture) if key[2] == 0}
    for category in ("farm", "mine"):
        entry, = [v for k, v in zip(registry["keys"], registry["values"])
                  if k["value"] == fnv1a32(guids[category])]
        assert icons[entry["icon"]["image"]] == "mapmarker_" + category
        assert entry["sortingCategory"] == "Locations" and entry["showAboveFogOfWar"]
        assert not any(entry[field] for field in ("showLabel", "showRange", "isFastTravelDestination", "isCustomMarkerType"))

    template = "keen::ecs::TemplateResource"
    marker = "keen::ecs::MapMarker"
    selected = {}
    for key in keys(template):
        b = archive.read(key)
        base, count = blob_array(b, offset(template, "components"))
        components = {}
        for i in range(count):
            start = base + i * 12
            type_id, rel, size = struct.unpack_from("<IiI", b, start)
            at = start + 4 + rel
            components[types.name(type_id)] = b[at:at+size]
        row = components.get(marker)
        if not row or row[:16] not in places:
            continue
        name, category = places[row[:16]]
        assert row[16:32] == guids[category] and not any(row[32:37])
        assert fnv1a32(row[:16]) not in references
        assert {"keen::ecs::Location", "keen::ecs::StaticTransform", "keen::ecs::MapMarkerVisibilityState"} <= components.keys()
        req = decode("keen::ecs::RuntimeMapMarkerUnlockRequirements", components["keen::ecs::RuntimeMapMarkerUnlockRequirements"])
        assert not req["completedStateQuery"]["knowledgeOrQueryId"]["value"]
        ids = []
        for field in ("hintStateQuery", "visibleStateQuery"):
            q = req[field]
            if not q["knowledgeOrQueryId"]["value"] and field == "hintStateQuery":
                continue
            assert q["type"] == "SimpleBool" and q["compareOperator"] == "Equals"
            assert q["compareValue"] == 1 and q["isExplicitPlayerKnowledgeQuery"]
            ids.append(q["knowledgeOrQueryId"]["value"])
        selected[key.guid] = name, ids

    scene = "keen::SceneResource"
    def cells(key):
        x, y = struct.unpack_from("<II", archive.read(key), offset(scene, "entityChunkCount"))
        return x * y
    world = max(keys(scene), key=cells)
    chunk = "keen::SceneEntityChunkResource"
    key, = (k for k in keys(chunk) if k.guid == world.guid and k[2] == cells(world))
    b = archive.read(key)
    tb, _ = blob_array(b, offset(chunk, "templates"))
    eb, count = blob_array(b, offset(chunk, "entities"))
    spawn = offset(chunk, "spawnData")
    sd = "keen::SceneEntityChunkSpawnData"
    entries, _ = blob_array(b, spawn + offset(sd, "entries"))
    indices, _ = blob_array(b, spawn + offset(sd, "indices"))
    variants, _ = blob_array(b, spawn + offset(sd, "components"))
    seen = Counter()
    for i in range(count):
        at = eb + i * types.get("keen::SceneEntityChunkSpawnEntry")["size"]
        template_at = tb + 16 * struct.unpack_from("<H", b, at)[0]
        target = selected.get(guid_text(b[template_at:template_at+16]))
        if target is None:
            continue
        name, ids = target
        seen[name] += 1
        pos = indices + struct.unpack_from("<H", b, entries + 4*i + 2)[0]
        if b[pos]:
            start = struct.unpack_from("<H", b, pos+1)[0]
            for j in range(start, start + b[pos]):
                kind = types.name(struct.unpack_from("<I", b, variants + j*12)[0])
                assert kind in ("keen::ecs::SceneKnowledgeTrigger", "keen::ecs::KnowledgeQuery"), kind
        xyz = tuple(round(v/65536) for v in struct.unpack_from("<III", b, at+2))
        print(name, xyz, "discovery/hint query IDs", [hex(v) for v in ids])
    assert seen == {name: 1 for name, _ in places.values()}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    verify(parser.parse_args().game)

"""Print committed records from a Worst Map experiment trace, including after a crash."""
import struct
import sys
from pathlib import Path

HEADER = struct.Struct("<8s6I")
ROW = struct.Struct("<4I8Q2I")
OPS = ("invalid", "scene", "root", "registry", "unregister", "drop-view",
       "return-ticket", "forward", "returned")


def read(path):
    with path.open("rb") as f:
        magic, size, limit, claimed, dropped, _, _ = HEADER.unpack(f.read(HEADER.size))
        if (magic, size, limit) != (b"WMTRACE1", ROW.size, 16384):
            raise ValueError("Unsupported trace header")
        print(f"claimed={claimed} capacity={limit} overflow={dropped}")
        for i in range(min(claimed, limit)):
            raw = f.read(size)
            if len(raw) != size:
                print(f"{i+1}: truncated")
                break
            seq, call, op, thread, obj, reg, image, ui, ticket, use, nxt, done, valid, count = ROW.unpack(raw)
            if seq != i + 1:
                print(f"{i+1}: incomplete")
                continue
            name = OPS[op] if op < len(OPS) else f"unknown-{op}"
            line = f"{seq} call={call} thread={thread} {name}"
            if op in (1, 2, 3):
                line += (f" object={obj:#x} pool_root={reg:#x} pool_scene={image:#x} ticket={ticket}"
                         f" registrations={count} last_draw_or_upload={use} clock={valid} next={nxt} completed={done}")
            elif op in (4, 5, 6):
                line += (f" object={obj:#x} registry={reg:#x} image={image:#x} ui={ui}"
                         f" ticket={ticket} last_draw_or_upload={use}")
            print(line)


if __name__ == "__main__":
    for arg in sys.argv[1:]:
        read(Path(arg))

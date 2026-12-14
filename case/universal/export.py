"""Render print-oriented parts with OpenSCAD and check the exported solids."""
from collections import Counter
from pathlib import Path
import struct
import subprocess

HERE = Path(__file__).resolve().parent
OUT = HERE.parents[1] / "build" / "print"


def check(path):
    data = path.read_bytes()
    edges = Counter()
    volume = 0
    bottom = float("inf")
    for tri in struct.iter_unpack("<12fH", data[84:]):
        a, b, c = tri[3:6], tri[6:9], tri[9:12]
        bottom = min(bottom, a[2], b[2], c[2])
        edges.update(((a, b), (b, c), (c, a)))
        volume += sum(a[i] * (b[i-2] * c[i-1] - b[i-1] * c[i-2])
                      for i in range(3)) / 6
    assert abs(bottom) < 0.001 and volume > 0, path
    assert all(a != b and count == edges[b, a] == 1
               for (a, b), count in edges.items()), path
    return volume


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    volumes = {}
    for part in "tray left right button plain ink teal coral gold lid".split():
        dest = OUT / (part + ".stl")
        subprocess.run(["openscad", "--export-format", "binstl", "-D",
                        f'part="{part}"', "-o", dest, HERE / "universal.scad"], check=True)
        volumes[part] = check(dest)
    decorated = sum(volumes[k] for k in ("lid", "ink", "teal", "coral", "gold"))
    assert abs(volumes["plain"] - decorated) < 0.1, volumes
    print("All parts closed, on the bed and lid volumes matched.", OUT)

#!/usr/bin/env python3
"""Render the populated reader PCB with KiCad and Blender.

Steps:
  1. Copy the board to the work folder and give J1 and Y1 the 3D models the
     real parts look like (the footprints have none or a taller one).
  2. Export the board with its component models as GLB, and the copper,
     mask and silkscreen layers as SVG (kicad-cli).
  3. Turn the layers into textures (rsvg-convert, Pillow).
  4. Build the scene and render it in Blender (scene.py).

Tools are found on PATH or through KICAD_CLI and BLENDER. Windows programs
(.exe) work from WSL: their paths are converted with wslpath.

  python3 pcb/32u4/render/render.py                 # hero and top view to img/
  python3 pcb/32u4/render/render.py --views hero --samples 64 --width 800
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageFilter, ImageOps

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[2]
BOARD = HERE.parent / "dmg-gbc-cartridge-reader.kicad_pcb"
CASE = REPO / "case" / "32u4" / "bottom_plate_32u4.stl"
LAYERS = ["F.Cu", "F.Mask", "F.SilkS", "B.Cu", "B.Mask", "B.SilkS"]
PX_PER_MM = 64

# J1 has no model: the Lumberg mini-B in the KiCad library has the same pin
# pitch; its pegs sit 3.6 mm from the Wuerth footprint's origin.
J1_MODEL = """\t\t(model "${KICAD10_3DMODEL_DIR}/Connector_USB.3dshapes/USB_Mini-B_Lumberg_2486_01_Horizontal.step"
\t\t\t(offset (xyz 0 -3.6 0))
\t\t\t(scale (xyz 1 1 1))
\t\t\t(rotate (xyz 0 0 0))
\t\t)
"""
# The board carries a low HC-49/S crystal, not the 13.5 mm HC-49/U.
Y1_FROM = "Crystal_HC49-U_Vertical.step"
Y1_TO = "Crystal_HC49-4H_Vertical.step"


WINDOWS_TOOLS = {  # preferred on WSL: these reach the GPU through OptiX
    "KICAD_CLI": "/mnt/c/Program Files/KiCad/*/bin/kicad-cli.exe",
    "BLENDER": "/mnt/c/Program Files/Blender Foundation/Blender*/blender.exe",
}


def tool(env, *names):
    if os.environ.get(env):
        return os.environ[env]
    found = sorted(Path("/").glob(WINDOWS_TOOLS[env].lstrip("/")))
    if found:
        return str(found[-1])
    for name in names:
        if shutil.which(name):
            return shutil.which(name)
    sys.exit(f"{env}: tool not found; set {env}")


def native(exe, path):
    """Path as the program exe expects it (Windows path for an .exe on WSL)."""
    if exe.lower().endswith(".exe") and shutil.which("wslpath"):
        return subprocess.check_output(["wslpath", "-w", str(path)], text=True).strip()
    return str(path)


def run(cmd):
    print("+", " ".join(cmd), flush=True)
    subprocess.run(cmd, check=True)


def patch_board(src, dst):
    text = src.read_text(encoding="utf-8")
    starts = [m.start() for m in re.finditer(r"\n\t\(footprint \"", text)] + [len(text)]
    for a, b in zip(starts, starts[1:]):
        block = text[a:b]
        if '(property "Reference" "J1"' in block and "(model " not in block:
            end = block.rstrip().rfind(")")
            text = text[:a] + block[:end] + J1_MODEL + "\t" + block[end:] + text[b:]
            break
    text = text.replace(Y1_FROM, Y1_TO)
    dst.write_text(text, encoding="utf-8")


def textures(svg_dir, out_dir):
    width_mm = None
    for layer in LAYERS:
        svg = svg_dir / f"{layer}.svg"
        if width_mm is None:
            width_mm = float(re.search(r'width="([\d.]+)mm"', svg.read_text()).group(1))
        raw = out_dir / f"{layer}.raw.png"
        width = round(width_mm * PX_PER_MM)
        if shutil.which("rsvg-convert"):
            run(["rsvg-convert", "-w", str(width), "-b", "white", str(svg), "-o", str(raw)])
        else:
            run(["inkscape", str(svg), "-w", str(width), "-b", "white", "-o", str(raw)])
        img = ImageOps.invert(Image.open(raw).convert("L"))  # features white
        raw.unlink()
        img.save(out_dir / f"{layer}.png")
        if layer.endswith(".Cu"):
            # Soft copper for the relief under the mask.
            img.filter(ImageFilter.GaussianBlur(2.5)).save(out_dir / f"{layer}.soft.png")
            # Copper with the drill holes closed, at quarter size, so plated
            # hole walls can pick up the copper around them.
            small = img.resize((img.width // 4, img.height // 4), Image.BILINEAR)
            small.filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.MinFilter(9)) \
                 .save(out_dir / f"{layer}.closed.png")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--work", type=Path, default=REPO / "build" / "render")
    ap.add_argument("--out", type=Path, default=REPO / "img")
    ap.add_argument("--views", default="hero,top", help="hero, top, bottom")
    ap.add_argument("--samples", type=int, default=1024)
    ap.add_argument("--width", type=int, default=1600)
    ap.add_argument("--skip-export", action="store_true", help="reuse the KiCad exports in --work")
    ap.add_argument("--save-blend", action="store_true", help="also write scene.blend to --work")
    args = ap.parse_args()

    work = args.work.resolve()
    layers = work / "layers"
    layers.mkdir(parents=True, exist_ok=True)
    board = work / BOARD.name
    glb = work / "board.glb"

    if not args.skip_export:
        kicad = tool("KICAD_CLI", "kicad-cli")
        patch_board(BOARD, board)
        shutil.copy(BOARD.with_suffix(".kicad_pro"), work)
        run([kicad, "pcb", "export", "glb", "-f", "--subst-models", "--cut-vias-in-body",
             "-o", native(kicad, glb), native(kicad, board)])
        for layer in LAYERS:
            run([kicad, "pcb", "export", "svg", "--mode-single", "--black-and-white",
                 "--exclude-drawing-sheet", "--page-size-mode", "2", "--drill-shape-opt", "2",
                 "-l", layer, "-o", native(kicad, layers / f"{layer}.svg"), native(kicad, board)])
        textures(layers, layers)

    blender = tool("BLENDER", "blender")
    args.out.mkdir(parents=True, exist_ok=True)
    cmd = [blender, "-b", "--factory-startup", "--python", native(blender, HERE / "scene.py"), "--",
           "--glb", native(blender, glb), "--pcb", native(blender, board),
           "--layers", native(blender, layers), "--case", native(blender, CASE),
           "--out", native(blender, args.out.resolve()), "--views", args.views,
           "--samples", str(args.samples), "--width", str(args.width)]
    if args.save_blend:
        cmd += ["--save-blend", native(blender, work / "scene.blend")]
    run(cmd)


if __name__ == "__main__":
    main()

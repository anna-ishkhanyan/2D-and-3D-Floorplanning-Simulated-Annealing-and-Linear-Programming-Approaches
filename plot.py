"""
plot.py — draw floorplan block layouts from .out files.

Produces two images per file:
  1. 2D layer view  — one subplot per layer, saved to <outdir>/plots/<stem>_2d.png
  2. 3D block view  — perspective cuboid rendering for multi-layer designs,
                      saved to <outdir>/plots/<stem>_3d.png

Output directories:
  - Files in output_pa2/ or any directory  → <that_dir>/plots/
  - Files in output_3d/                    → output_3d/plots/

Usage:
    python3 plot.py                          # all .out files in output_pa2/
    python3 plot.py output_3d                # all .out files in a directory
    python3 plot.py output_3d/n50_2L_SP.out  # single file
    python3 plot.py output_pa2 output_3d     # multiple directories
"""

import sys
import os
import glob
import re
import math
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import matplotlib.patches as mpatches
from matplotlib.patches import FancyBboxPatch
import numpy as np

try:
    from mpl_toolkits.mplot3d import Axes3D                  # noqa: F401
    from mpl_toolkits.mplot3d.art3d import Poly3DCollection
    HAS_3D = True
except ImportError:
    HAS_3D = False


# ── Parser ────────────────────────────────────────────────────────────────────

def parse_out(path):
    info = {"representation": "?", "num_layers": 1, "footprint_w": 0,
            "footprint_h": 0, "tsv_count": 0, "cost": 0.0}
    modules = []

    with open(path) as f:
        for line in f:
            line = line.strip()
            if line.startswith("Representation"):
                info["representation"] = line.split()[1]
            elif line.startswith("NumLayers"):
                info["num_layers"] = int(line.split()[1])
            elif line.startswith("FootprintWidth"):
                info["footprint_w"] = int(line.split()[1])
            elif line.startswith("FootprintHeight"):
                info["footprint_h"] = int(line.split()[1])
            elif line.startswith("TSVCount"):
                info["tsv_count"] = int(line.split()[1])
            elif line.startswith("Cost"):
                info["cost"] = float(line.split()[1])
            elif line.startswith("Module"):
                m = re.match(
                    r"Module\s+(\d+)\s+name=(\S+)\s+x=(\d+)\s+y=(\d+)"
                    r"\s+z=(\d+)\s+w=(\d+)\s+h=(\d+)", line)
                if m:
                    modules.append({
                        "id":   int(m.group(1)),
                        "name": m.group(2),
                        "x":    int(m.group(3)),
                        "y":    int(m.group(4)),
                        "z":    int(m.group(5)),
                        "w":    int(m.group(6)),
                        "h":    int(m.group(7)),
                    })
    return info, modules


# ── Colour palette ────────────────────────────────────────────────────────────

def make_palette(n):
    cmap = matplotlib.colormaps["tab20"]
    return [cmap(i % 20) for i in range(n)]


# ── 2D layer view ─────────────────────────────────────────────────────────────

def draw_2d(info, modules, palette, stem, out_dir):
    num_layers = info["num_layers"]
    fw, fh     = info["footprint_w"], info["footprint_h"]
    rep        = info["representation"]
    tsv        = info["tsv_count"]
    cost       = info["cost"]
    benchmark  = re.sub(r"_(SP|ST)(_.*)?$", "", stem)

    layers = {z: [] for z in range(num_layers)}
    for mod in modules:
        layers[mod["z"]].append(mod)

    ncols   = num_layers
    fig_w   = max(6, 5 * ncols)
    fig, axes = plt.subplots(1, ncols, figsize=(fig_w, 6), squeeze=False)

    fig.suptitle(
        f"{benchmark}  ·  {rep}  ·  {num_layers}-layer\n"
        f"Footprint {fw}×{fh}   TSVs={tsv}   Cost={cost:.0f}",
        fontsize=12, fontweight="bold")

    for z in range(num_layers):
        ax   = axes[0][z]
        mods = layers[z]

        ax.add_patch(mpatches.Rectangle(
            (0, 0), fw, fh,
            linewidth=1.5, edgecolor="#aaaaaa", facecolor="#f8f8f8", zorder=0))

        for mod in mods:
            color = palette[mod["id"]]
            rect  = FancyBboxPatch(
                (mod["x"] + 1, mod["y"] + 1),
                max(mod["w"] - 2, 1), max(mod["h"] - 2, 1),
                boxstyle="round,pad=0",
                linewidth=0.8, edgecolor="white",
                facecolor=color, alpha=0.85, zorder=1)
            ax.add_patch(rect)

            font_size = min(7, max(4, int(mod["w"] * mod["h"] / max(fw * fh, 1) * 200)))
            ax.text(mod["x"] + mod["w"] / 2, mod["y"] + mod["h"] / 2,
                    mod["name"], ha="center", va="center",
                    fontsize=font_size, color="black", fontweight="bold",
                    zorder=2, clip_on=True)

        ax.set_xlim(0, fw)
        ax.set_ylim(0, fh)
        ax.set_aspect("equal")
        ax.set_title(f"Layer {z}  ({len(mods)} modules)", fontsize=10)
        ax.set_xlabel("x")
        ax.set_ylabel("y")
        ax.tick_params(labelsize=7)
        ax.grid(True, linestyle="--", linewidth=0.4, alpha=0.5)

    plt.tight_layout()
    out_path = os.path.join(out_dir, f"{stem}_2d.png")
    plt.savefig(out_path, dpi=150, bbox_inches="tight")
    plt.close(fig)
    print(f"    2D saved: {out_path}")


# ── 3D cuboid view ────────────────────────────────────────────────────────────

def _cuboid_faces(x0, y0, z0, x1, y1, z1):
    """Return the 6 faces of a cuboid as lists of (x,y,z) vertices."""
    return [
        [(x0,y0,z0),(x1,y0,z0),(x1,y1,z0),(x0,y1,z0)],  # bottom
        [(x0,y0,z1),(x1,y0,z1),(x1,y1,z1),(x0,y1,z1)],  # top
        [(x0,y0,z0),(x1,y0,z0),(x1,y0,z1),(x0,y0,z1)],  # front
        [(x0,y1,z0),(x1,y1,z0),(x1,y1,z1),(x0,y1,z1)],  # back
        [(x0,y0,z0),(x0,y1,z0),(x0,y1,z1),(x0,y0,z1)],  # left
        [(x1,y0,z0),(x1,y1,z0),(x1,y1,z1),(x1,y0,z1)],  # right
    ]


def draw_3d(info, modules, palette, stem, out_dir):
    if not HAS_3D:
        print("    3D view skipped: mpl_toolkits.mplot3d not available.")
        return

    num_layers = info["num_layers"]
    fw, fh     = info["footprint_w"], info["footprint_h"]
    rep        = info["representation"]
    tsv        = info["tsv_count"]
    cost       = info["cost"]
    benchmark  = re.sub(r"_(SP|ST)(_.*)?$", "", stem)

    # Each layer occupies [z_base, z_base + THICK] in the z dimension.
    # A visible gap between layers makes the stacking clear.
    THICK = max(fw, fh) * 0.08   # layer thickness proportional to footprint
    GAP   = THICK * 0.5

    fig  = plt.figure(figsize=(12, 8))
    ax   = fig.add_subplot(111, projection="3d")

    for mod in modules:
        x0 = mod["x"]
        y0 = mod["y"]
        x1 = x0 + mod["w"]
        y1 = y0 + mod["h"]
        z0 = mod["z"] * (THICK + GAP)
        z1 = z0 + THICK

        faces = _cuboid_faces(x0, y0, z0, x1, y1, z1)
        color = palette[mod["id"]]

        # Top face brighter, sides slightly darker for depth cue.
        alphas = [0.25, 0.85, 0.55, 0.55, 0.55, 0.55]
        for face, alpha in zip(faces, alphas):
            poly = Poly3DCollection([face], alpha=alpha,
                                    facecolor=color, edgecolor="white",
                                    linewidth=0.3)
            ax.add_collection3d(poly)

        # Label on the top face.
        cx = (x0 + x1) / 2
        cy = (y0 + y1) / 2
        font_size = min(6, max(4, int(mod["w"] * mod["h"] / max(fw * fh, 1) * 150)))
        ax.text(cx, cy, z1 + THICK * 0.05, mod["name"],
                ha="center", va="bottom",
                fontsize=font_size, color="black", fontweight="bold")

    # Outline planes (transparent floor per layer).
    for z in range(num_layers):
        z_base = z * (THICK + GAP)
        floor  = [(0, 0, z_base), (fw, 0, z_base),
                  (fw, fh, z_base), (0, fh, z_base)]
        ax.add_collection3d(Poly3DCollection([floor], alpha=0.04,
                                             facecolor="gray", edgecolor="#aaaaaa",
                                             linewidth=0.8))
        ax.text(fw * 1.02, 0, z_base + THICK / 2,
                f"L{z}", fontsize=9, color="#444444", va="center")

    # Axis formatting.
    z_max = num_layers * (THICK + GAP)
    ax.set_xlim(0, fw)
    ax.set_ylim(0, fh)
    ax.set_zlim(0, z_max)
    ax.set_xlabel("X", labelpad=6)
    ax.set_ylabel("Y", labelpad=6)
    ax.set_zlabel("Layer", labelpad=6)
    ax.set_zticks([z * (THICK + GAP) + THICK / 2 for z in range(num_layers)])
    ax.set_zticklabels([f"L{z}" for z in range(num_layers)])
    ax.view_init(elev=25, azim=-55)
    ax.set_box_aspect([fw, fh, z_max * 1.5])

    fig.suptitle(
        f"{benchmark}  ·  {rep}  ·  {num_layers}-layer 3D view\n"
        f"Footprint {fw}×{fh}   TSVs={tsv}   Cost={cost:.0f}",
        fontsize=12, fontweight="bold", y=0.97)

    fig.subplots_adjust(left=0.05, right=0.95, top=0.88, bottom=0.05)
    out_path = os.path.join(out_dir, f"{stem}_3d.png")
    plt.savefig(out_path, dpi=150, bbox_inches="tight")
    plt.close(fig)
    print(f"    3D saved: {out_path}")


# ── Entry point for one file ──────────────────────────────────────────────────

def process_file(path):
    info, modules = parse_out(path)
    if not modules:
        print(f"  No modules in {path}, skipping.")
        return

    # Always save to <output_dir>/plots/
    out_dir = os.path.join(os.path.dirname(os.path.abspath(path)), "plots")
    os.makedirs(out_dir, exist_ok=True)

    stem    = os.path.splitext(os.path.basename(path))[0]
    palette = make_palette(len(modules))

    print(f"  {os.path.basename(path)}  ({info['num_layers']} layers, "
          f"{len(modules)} modules)")

    draw_2d(info, modules, palette, stem, out_dir)

    if info["num_layers"] > 1:
        draw_3d(info, modules, palette, stem, out_dir)


# ── Collect files from CLI arguments ─────────────────────────────────────────

def collect_files(args):
    files = []
    for arg in args:
        if os.path.isdir(arg):
            found = sorted(
                glob.glob(os.path.join(arg, "*_SP.out")) +
                glob.glob(os.path.join(arg, "*_ST.out")))
            if not found:
                found = sorted(glob.glob(os.path.join(arg, "*.out")))
            files.extend(found)
        elif os.path.isfile(arg):
            files.append(arg)
        else:
            print(f"Warning: '{arg}' is not a file or directory, skipping.")
    return files


# ── Main ──────────────────────────────────────────────────────────────────────

def main():
    if len(sys.argv) > 1:
        files = collect_files(sys.argv[1:])
    else:
        # Default: process both output directories if they exist.
        files = []
        for default_dir in ("output_pa2", "output_3d"):
            if os.path.isdir(default_dir):
                files.extend(collect_files([default_dir]))
        if not files:
            sys.exit("No .out files found. Pass a directory or file path as argument.")

    if not files:
        sys.exit("No .out files found.")

    print(f"Processing {len(files)} file(s)...\n")
    for path in files:
        process_file(path)

    print("\nDone.")


if __name__ == "__main__":
    main()

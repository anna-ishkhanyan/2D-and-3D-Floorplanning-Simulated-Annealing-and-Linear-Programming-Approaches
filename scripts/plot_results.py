#!/usr/bin/env python3
"""
plot_results.py
===============
1. Reads results_summary.csv and saves four publication-ready comparison PNG plots.
2. Scans output_3d/ for .out placement files and generates:
   - Per-layer 2D floor-plan plots  (<stem>_layer<k>.png)
   - Combined 3D stacked-layout plot (<stem>_3d.png)

Usage:
    python3 scripts/plot_results.py [path/to/results_summary.csv]
"""

import sys
import os
import re
import pandas as pd
import matplotlib
matplotlib.use("Agg")          # headless — no display required
import matplotlib.pyplot as plt
import matplotlib.patches as mpatches
import matplotlib.ticker as ticker
from mpl_toolkits.mplot3d.art3d import Poly3DCollection
import numpy as np


# ══════════════════════════════════════════════════════════════════════════════
# CSV comparison plots  (original functionality — unchanged)
# ══════════════════════════════════════════════════════════════════════════════

csv_path = sys.argv[1] if len(sys.argv) > 1 else "output_pa2/results_summary.csv"
if not os.path.exists(csv_path):
    print(f"CSV not found: {csv_path}")
    sys.exit(1)

df = pd.read_csv(csv_path)

# Normalize column names — handle both old schema (pre tsv_weight) and new schema.
if "tsv_weight"       not in df.columns: df["tsv_weight"]       = 0.0
if "runtime_seconds"  not in df.columns: df["runtime_seconds"]  = 0.0
if "tsv_count"        not in df.columns: df["tsv_count"]        = 0
if "layers"           not in df.columns and "num_layers"  in df.columns:
    df.rename(columns={"num_layers": "layers"}, inplace=True)
if "outline_satisfied" not in df.columns and "feasible"   in df.columns:
    df.rename(columns={"feasible": "outline_satisfied"}, inplace=True)

out_dir = os.path.join(os.path.dirname(csv_path), "plots")
os.makedirs(out_dir, exist_ok=True)

def save(fig, name):
    path = os.path.join(out_dir, name)
    fig.savefig(path, dpi=150, bbox_inches="tight")
    plt.close(fig)
    print(f"  Saved: {path}")


# Use only the default tsv_weight rows for the main comparison plots
# (avoids duplicating benchmarks when the sweep is on).
default_weight = df["tsv_weight"].max()
main_df = df[df["tsv_weight"] == default_weight].copy()

benchmarks = sorted(main_df["benchmark"].unique())
x = np.arange(len(benchmarks))
width = 0.35

SP = main_df[main_df["representation"] == "SP"].set_index("benchmark")
ST = main_df[main_df["representation"] == "ST"].set_index("benchmark")

# ── Plot 1: Bounding-box area SP vs ST ───────────────────────────────────────

fig, ax = plt.subplots(figsize=(max(8, len(benchmarks) * 1.2), 5))
sp_area = [SP.loc[b, "area"] if b in SP.index else 0 for b in benchmarks]
st_area = [ST.loc[b, "area"] if b in ST.index else 0 for b in benchmarks]
ax.bar(x - width / 2, sp_area, width, label="SP", color="#4C72B0")
ax.bar(x + width / 2, st_area, width, label="ST", color="#DD8452")
ax.set_xticks(x); ax.set_xticklabels(benchmarks, rotation=30, ha="right")
ax.set_ylabel("Bounding-box area"); ax.set_title("Floorplan Area: SP vs ST")
ax.legend(); ax.yaxis.set_major_formatter(ticker.FuncFormatter(lambda v, _: f"{v:,.0f}"))
ax.grid(axis="y", alpha=0.3)
save(fig, "area_sp_vs_st.png")

# ── Plot 2: TSV count SP vs ST ────────────────────────────────────────────────

fig, ax = plt.subplots(figsize=(max(8, len(benchmarks) * 1.2), 5))
sp_tsv = [SP.loc[b, "tsv_count"] if b in SP.index else 0 for b in benchmarks]
st_tsv = [ST.loc[b, "tsv_count"] if b in ST.index else 0 for b in benchmarks]
ax.bar(x - width / 2, sp_tsv, width, label="SP", color="#4C72B0")
ax.bar(x + width / 2, st_tsv, width, label="ST", color="#DD8452")
ax.set_xticks(x); ax.set_xticklabels(benchmarks, rotation=30, ha="right")
ax.set_ylabel("TSV count"); ax.set_title("TSV Count: SP vs ST")
ax.legend(); ax.grid(axis="y", alpha=0.3)
save(fig, "tsv_sp_vs_st.png")

# ── Plot 3: Area vs TSV scatter (colored by representation) ───────────────────

fig, ax = plt.subplots(figsize=(8, 6))
colors  = {"SP": "#4C72B0", "ST": "#DD8452"}
markers = {"SP": "o",       "ST": "s"}
for rep in ["SP", "ST"]:
    sub = main_df[main_df["representation"] == rep]
    ax.scatter(sub["tsv_count"], sub["area"],
               c=colors[rep], marker=markers[rep],
               s=80, alpha=0.85, label=rep, edgecolors="white", linewidths=0.5)
    for _, row in sub.iterrows():
        ax.annotate(row["benchmark"], (row["tsv_count"], row["area"]),
                    fontsize=6, alpha=0.7, xytext=(4, 2), textcoords="offset points")
ax.set_xlabel("TSV count"); ax.set_ylabel("Bounding-box area")
ax.set_title("Area vs TSV Count (colored by representation)")
ax.legend(); ax.yaxis.set_major_formatter(ticker.FuncFormatter(lambda v, _: f"{v:,.0f}"))
ax.grid(alpha=0.3)
save(fig, "area_vs_tsv_scatter.png")

# ── Plot 4: Runtime SP vs ST ──────────────────────────────────────────────────

fig, ax = plt.subplots(figsize=(max(8, len(benchmarks) * 1.2), 5))
sp_rt = [SP.loc[b, "runtime_seconds"] if b in SP.index else 0 for b in benchmarks]
st_rt = [ST.loc[b, "runtime_seconds"] if b in ST.index else 0 for b in benchmarks]
ax.bar(x - width / 2, sp_rt, width, label="SP", color="#4C72B0")
ax.bar(x + width / 2, st_rt, width, label="ST", color="#DD8452")
ax.set_xticks(x); ax.set_xticklabels(benchmarks, rotation=30, ha="right")
ax.set_ylabel("Runtime (seconds)"); ax.set_title("Runtime: SP vs ST")
ax.legend(); ax.grid(axis="y", alpha=0.3)
save(fig, "runtime_sp_vs_st.png")

# ── TSV weight sweep plots (only when sweep data is present) ──────────────────

sweep_weights = sorted(df["tsv_weight"].unique())
if len(sweep_weights) > 1:
    for bench in df["benchmark"].unique():
        bdf = df[df["benchmark"] == bench]
        fig, axes = plt.subplots(1, 2, figsize=(12, 4))
        fig.suptitle(f"TSV weight sweep — {bench}", fontsize=12)
        for rep, color in [("SP", "#4C72B0"), ("ST", "#DD8452")]:
            sub = bdf[bdf["representation"] == rep].sort_values("tsv_weight")
            if sub.empty:
                continue
            axes[0].plot(sub["tsv_weight"], sub["area"],      marker="o", label=rep, color=color)
            axes[1].plot(sub["tsv_weight"], sub["tsv_count"], marker="o", label=rep, color=color)
        axes[0].set_xlabel("lambda_tsv"); axes[0].set_ylabel("Bounding-box area")
        axes[0].set_title("Area vs TSV weight"); axes[0].legend(); axes[0].grid(alpha=0.3)
        axes[1].set_xlabel("lambda_tsv"); axes[1].set_ylabel("TSV count")
        axes[1].set_title("TSV count vs TSV weight"); axes[1].legend(); axes[1].grid(alpha=0.3)
        save(fig, f"sweep_{bench}.png")

print(f"\nAll CSV plots saved to: {out_dir}")


# ══════════════════════════════════════════════════════════════════════════════
# 3D layout plots  (new functionality)
# ══════════════════════════════════════════════════════════════════════════════

OUT3D_DIR = "output_3d"

# Colors per layer (up to 8; wraps for more)
_LAYER_COLORS = [
    "#4C72B0", "#DD8452", "#55A868", "#C44E52",
    "#8172B2", "#937860", "#DA8BC3", "#64B5CD",
]

# Colors per module type (first letter of name)
_TYPE_COLORS = {"L": "#4C72B0", "M": "#DD8452", "D": "#55A868"}
_TYPE_LABELS = {"L": "Logic",   "M": "Memory",  "D": "DRAM"}
_DEFAULT_COLOR = "#937860"


def _type_color(name: str) -> str:
    return _TYPE_COLORS.get(name[0].upper() if name else "", _DEFAULT_COLOR)


def _type_label(name: str) -> str:
    return _TYPE_LABELS.get(name[0].upper() if name else "", "Other")


def _stem_parts(stem: str):
    """'hbm_4L_SP' → ('hbm_4L', 'SP');  'n50_2L_ST_w10' → ('n50_2L', 'ST')."""
    m = re.match(r"^(.+)_(SP|ST)(?:_w\d+)?$", stem)
    return (m.group(1), m.group(2)) if m else (stem, "")


# ── Parser ────────────────────────────────────────────────────────────────────

def parse_out_file(path: str) -> dict:
    """Parse a .out placement file into a dict with header fields and a module list."""
    data = {
        "representation": "",
        "num_layers": 0,
        "tsv_weight": 0.0,
        "footprint_width": 0,
        "footprint_height": 0,
        "tsv_count": 0,
        "cost": 0.0,
        "modules": [],          # list of {id, name, x, y, z, w, h}
    }
    mod_re = re.compile(
        r"Module\s+(\d+)\s+name=(\S+)\s+x=(\d+)\s+y=(\d+)"
        r"\s+z=(\d+)\s+w=(\d+)\s+h=(\d+)"
    )
    in_modules = False
    with open(path) as f:
        for raw in f:
            line = raw.strip()
            if not line:
                continue
            if line.startswith("Representation "):
                data["representation"] = line.split()[1]
            elif line.startswith("NumLayers "):
                data["num_layers"] = int(line.split()[1])
            elif line.startswith("TSVWeight "):
                data["tsv_weight"] = float(line.split()[1])
            elif line.startswith("FootprintWidth "):
                data["footprint_width"] = int(line.split()[1])
            elif line.startswith("FootprintHeight "):
                data["footprint_height"] = int(line.split()[1])
            elif line.startswith("TSVCount "):
                data["tsv_count"] = int(line.split()[1])
            elif line.startswith("Cost "):
                data["cost"] = float(line.split()[1])
            elif line == "Modules":
                in_modules = True
            elif in_modules:
                m = mod_re.match(line)
                if m:
                    data["modules"].append({
                        "id":   int(m.group(1)),
                        "name": m.group(2),
                        "x":    int(m.group(3)),
                        "y":    int(m.group(4)),
                        "z":    int(m.group(5)),
                        "w":    int(m.group(6)),
                        "h":    int(m.group(7)),
                    })
    return data


# ── 2D layer plot ─────────────────────────────────────────────────────────────

def plot_layer_2d(data: dict, layer: int, stem: str, plots_dir: str):
    """Render a single layer as a 2D floor plan and save it."""
    fw   = data["footprint_width"]
    fh   = data["footprint_height"]
    mods = [m for m in data["modules"] if m["z"] == layer]
    bench, rep = _stem_parts(stem)

    # Proportional figure (long side ≤ 10 in)
    aspect = (fh / fw) if fw > 0 else 1.0
    fig_w  = min(10.0, 8.0)
    fig_h  = fig_w * aspect
    if fig_h > 10.0:
        fig_h = 10.0
        fig_w = fig_h / aspect

    fig, ax = plt.subplots(figsize=(fig_w, fig_h))
    ax.set_xlim(0, max(fw, 1))
    ax.set_ylim(0, max(fh, 1))
    ax.set_aspect("equal")
    ax.set_title(f"{bench} {rep} — Layer {layer}", fontsize=11)
    ax.set_xlabel("x"); ax.set_ylabel("y")

    # Global outline
    ax.add_patch(mpatches.FancyBboxPatch(
        (0, 0), fw, fh, boxstyle="square,pad=0",
        linewidth=1.5, edgecolor="black", facecolor="none"))

    # Minimum module dimension to print a label (1/30 of the larger footprint side)
    label_min = max(fw, fh) / 30.0

    types_seen = {}
    for mod in mods:
        fc = _type_color(mod["name"])
        ax.add_patch(mpatches.Rectangle(
            (mod["x"], mod["y"]), mod["w"], mod["h"],
            linewidth=0.5, edgecolor="white", facecolor=fc, alpha=0.82))
        if min(mod["w"], mod["h"]) >= label_min:
            ax.text(mod["x"] + mod["w"] / 2, mod["y"] + mod["h"] / 2,
                    mod["name"], ha="center", va="center",
                    fontsize=5, color="white", clip_on=True)
        lbl = _type_label(mod["name"])
        types_seen[lbl] = fc

    # Type legend
    handles = [mpatches.Patch(facecolor=c, label=l, alpha=0.82)
               for l, c in types_seen.items()]
    if handles:
        ax.legend(handles=handles, loc="upper right", fontsize=7, framealpha=0.8)

    ax.text(0.01, 0.99,
            f"Layer {layer}   {len(mods)} modules\n"
            f"Footprint {fw}×{fh}   TSVs total: {data['tsv_count']}",
            transform=ax.transAxes, fontsize=7, va="top",
            bbox=dict(boxstyle="round,pad=0.3", facecolor="white", alpha=0.75))

    out_path = os.path.join(plots_dir, f"{stem}_layer{layer}.png")
    fig.savefig(out_path, dpi=150, bbox_inches="tight")
    plt.close(fig)
    print(f"Generated: {out_path}")


# ── 3D layout plot ────────────────────────────────────────────────────────────

def _box_faces(x, y, z0, w, h, depth):
    """Six faces of a rectangular prism as lists of (x, y, z) vertex tuples."""
    x1, y1, z1 = x + w, y + h, z0 + depth
    return [
        [(x,  y,  z0), (x1, y,  z0), (x1, y1, z0), (x,  y1, z0)],   # bottom
        [(x,  y,  z1), (x1, y,  z1), (x1, y1, z1), (x,  y1, z1)],   # top
        [(x,  y,  z0), (x1, y,  z0), (x1, y,  z1), (x,  y,  z1)],   # front
        [(x,  y1, z0), (x1, y1, z0), (x1, y1, z1), (x,  y1, z1)],   # back
        [(x,  y,  z0), (x,  y1, z0), (x,  y1, z1), (x,  y,  z1)],   # left
        [(x1, y,  z0), (x1, y1, z0), (x1, y1, z1), (x1, y,  z1)],   # right
    ]


def plot_3d_layout(data: dict, stem: str, plots_dir: str):
    """Render the full multi-layer stack as a 3D plot and save it."""
    bench, rep = _stem_parts(stem)
    fw, fh     = data["footprint_width"], data["footprint_height"]
    # Use the actual max z in the module list as the authoritative layer count
    # (guards against missing or stale NumLayers in the header).
    num_layers = max((m["z"] for m in data["modules"]), default=0) + 1

    layer_depth = 0.8   # z-height of each layer slab in plot units
    layer_gap   = 0.4   # gap between adjacent slabs

    fig = plt.figure(figsize=(10, 8))
    ax  = fig.add_subplot(111, projection="3d")

    lcolors = [_LAYER_COLORS[k % len(_LAYER_COLORS)] for k in range(num_layers)]

    for mod in data["modules"]:
        k      = mod["z"]
        z_base = k * (layer_depth + layer_gap)
        faces  = _box_faces(mod["x"], mod["y"], z_base,
                            mod["w"], mod["h"], layer_depth)
        ax.add_collection3d(
            Poly3DCollection(faces, alpha=0.55,
                             facecolor=lcolors[k],
                             edgecolor="white", linewidth=0.25))

    # Bounding-box wireframe outline per layer
    corners_x = [0, fw, fw, 0,  0]
    corners_y = [0,  0, fh, fh, 0]
    for k in range(num_layers):
        z_base = k * (layer_depth + layer_gap)
        z_top  = z_base + layer_depth
        for z in (z_base, z_top):
            ax.plot(corners_x, corners_y, [z] * 5,
                    color="black", linewidth=0.7, alpha=0.35)
        for cx, cy in [(0, 0), (fw, 0), (fw, fh), (0, fh)]:
            ax.plot([cx, cx], [cy, cy], [z_base, z_top],
                    color="black", linewidth=0.7, alpha=0.35)

    z_max = num_layers * (layer_depth + layer_gap)
    ax.set_xlim(0, max(fw, 1))
    ax.set_ylim(0, max(fh, 1))
    ax.set_zlim(0, z_max)
    ax.set_xlabel("x", labelpad=4)
    ax.set_ylabel("y", labelpad=4)
    ax.set_zlabel("Layer", labelpad=4)

    z_ticks = [k * (layer_depth + layer_gap) + layer_depth / 2
               for k in range(num_layers)]
    ax.set_zticks(z_ticks)
    ax.set_zticklabels([str(k) for k in range(num_layers)])

    ax.set_title(f"{bench} {rep} — 3D Layout", fontsize=11)
    ax.view_init(elev=25, azim=-55)

    handles = [mpatches.Patch(facecolor=lcolors[k], label=f"Layer {k}", alpha=0.75)
               for k in range(num_layers)]
    ax.legend(handles=handles, loc="upper left", fontsize=8,
              bbox_to_anchor=(0.0, 1.0))

    ax.text2D(0.01, 0.01,
              f"Modules: {len(data['modules'])}   "
              f"TSVs: {data['tsv_count']}   "
              f"Footprint: {fw}×{fh}",
              transform=ax.transAxes, fontsize=7,
              bbox=dict(boxstyle="round,pad=0.3", facecolor="white", alpha=0.75))

    out_path = os.path.join(plots_dir, f"{stem}_3d.png")
    fig.savefig(out_path, dpi=150, bbox_inches="tight")
    plt.close(fig)
    print(f"Generated: {out_path}")


# ── Combined floorplan (mirrors plot.py — one subplot per layer) ──────────────

def _module_palette(n: int):
    cmap = matplotlib.colormaps["tab20"]
    return [cmap(i % 20) for i in range(n)]


def plot_floorplan(data: dict, stem: str, save_dir: str):
    """One figure with one subplot per layer; saved as <stem>_floorplan.png in save_dir."""
    mods       = data["modules"]
    num_layers = max((m["z"] for m in mods), default=0) + 1
    fw         = data["footprint_width"]
    fh         = data["footprint_height"]
    bench, rep = _stem_parts(stem)
    palette    = _module_palette(len(mods))

    by_layer = {z: [m for m in mods if m["z"] == z] for z in range(num_layers)}

    fig, axes = plt.subplots(1, num_layers,
                             figsize=(max(6, 5 * num_layers), 6),
                             squeeze=False)
    fig.suptitle(
        f"{bench}  ·  {rep}  ·  {num_layers}-layer\n"
        f"Footprint {fw}×{fh}   TSVs={data['tsv_count']}   Cost={data['cost']:.0f}",
        fontsize=12, fontweight="bold")

    for z in range(num_layers):
        ax   = axes[0][z]
        lmods = by_layer[z]

        ax.add_patch(mpatches.Rectangle(
            (0, 0), fw, fh,
            linewidth=1.5, edgecolor="#aaaaaa", facecolor="#f8f8f8", zorder=0))

        for mod in lmods:
            color = palette[mod["id"]]
            ax.add_patch(mpatches.FancyBboxPatch(
                (mod["x"] + 1, mod["y"] + 1),
                max(mod["w"] - 2, 1), max(mod["h"] - 2, 1),
                boxstyle="round,pad=0",
                linewidth=0.8, edgecolor="white",
                facecolor=color, alpha=0.85, zorder=1))
            font_size = min(7, max(5, int(mod["w"] * mod["h"] / max(fw * fh, 1) * 200)))
            ax.text(mod["x"] + mod["w"] / 2, mod["y"] + mod["h"] / 2,
                    mod["name"], ha="center", va="center",
                    fontsize=font_size, color="black",
                    fontweight="bold", zorder=2, clip_on=True)

        ax.set_xlim(0, fw); ax.set_ylim(0, fh)
        ax.set_aspect("equal")
        ax.set_title(f"Layer {z}  ({len(lmods)} modules)", fontsize=10)
        ax.set_xlabel("x"); ax.set_ylabel("y")
        ax.tick_params(labelsize=7)
        ax.grid(True, linestyle="--", linewidth=0.4, alpha=0.5)

    plt.tight_layout()
    out_path = os.path.join(save_dir, f"{stem}_floorplan.png")
    plt.savefig(out_path, dpi=150, bbox_inches="tight")
    plt.close(fig)
    print(f"Generated: {out_path}")


# ── Main scanner ──────────────────────────────────────────────────────────────

def generate_layout_plots(scan_dir: str):
    """Scan scan_dir for .out files and generate per-layer 2D + 3D layout plots."""
    if not os.path.isdir(scan_dir):
        print(f"\n{scan_dir}/ not found — skipping layout plots.")
        return

    plots_dir = os.path.join(scan_dir, "plots")
    os.makedirs(plots_dir, exist_ok=True)

    out_files = sorted(f for f in os.listdir(scan_dir) if f.endswith(".out"))
    if not out_files:
        print(f"\nNo .out files in {scan_dir}/ — skipping layout plots.")
        return

    print(f"\n── Layout plots: {scan_dir}/ ({len(out_files)} files → {plots_dir}) ──")
    layer_count = 0
    layout_count = 0

    for fname in out_files:
        stem = fname[:-4]
        path = os.path.join(scan_dir, fname)
        data = parse_out_file(path)

        if not data["modules"]:
            print(f"  Skipping {fname}: no modules parsed.")
            continue

        plot_floorplan(data, stem, scan_dir)   # <stem>_floorplan.png in scan_dir

        for layer in range(data["num_layers"]):
            plot_layer_2d(data, layer, stem, plots_dir)
            layer_count += 1

        plot_3d_layout(data, stem, plots_dir)
        layout_count += 1

    print(f"  → {layer_count} layer plot(s) and {layout_count} 3D plot(s) saved.")


# Generate for the CSV's own directory (e.g. output_pa2/) and for output_3d/.
csv_dir = os.path.dirname(os.path.abspath(csv_path))
generate_layout_plots(csv_dir)
if os.path.abspath(OUT3D_DIR) != csv_dir:
    generate_layout_plots(OUT3D_DIR)

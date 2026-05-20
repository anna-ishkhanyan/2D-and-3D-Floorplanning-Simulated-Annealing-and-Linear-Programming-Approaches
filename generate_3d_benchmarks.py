#!/usr/bin/env python3
"""
generate_3d_benchmarks.py
=========================
Creates synthetic 3D floorplanning benchmarks in the .block/.nets format
used by this project.  Benchmarks reflect both academic literature conventions
(N=50, N=100 logic designs adapted from MCNC style) and industry-style 3D
stacks (heterogeneous logic+memory, SoC multi-tier, HBM-style).

Outline sizing rule
-------------------
Each benchmark's outline is computed so that the auto-K formula in main.cpp
(with target_utilization=0.85) recovers exactly the intended K:

    outline_area = total_module_area / (K * DESIGN_UTIL)

where DESIGN_UTIL=0.80.  At 80% the actual utilization is comfortable;
with 85% as the auto-K threshold, ceil(total/(outline*0.85)) = K exactly.

Benchmarks
----------
n50_2L        50 logic modules, 2 layers   — academic style (MCNC-like but 3D)
n100_2L      100 logic modules, 2 layers   — larger academic benchmark
mem_logic_2L  30 logic + 10 memory banks, 2 layers  — heterogeneous logic/memory
soc_3L        30 logic + 30 memory,        3 layers  — SoC multi-tier stack
hbm_4L        16 logic base + 48 DRAM banks, 4 layers — HBM-style memory stack
"""

import math
import os
import random

DESIGN_UTIL   = 0.80   # utilization used when sizing the outline
AUTO_K_UTIL   = 0.85   # must match target_utilization in config.txt
OUT_DIR       = "input_3d"

os.makedirs(OUT_DIR, exist_ok=True)


# ── Module helpers ─────────────────────────────────────────────────────────────

def lognormal_module(rng, mean_area, sigma, min_dim=20, max_dim=3000):
    """One module with lognormally distributed area and uniform aspect ratio."""
    area = rng.lognormvariate(math.log(mean_area), sigma)
    ar   = rng.uniform(0.5, 2.0)
    w    = max(min_dim, min(max_dim, int(math.sqrt(area * ar))))
    h    = max(min_dim, min(max_dim, int(math.sqrt(area / ar))))
    return w, h


# ── Outline sizing ─────────────────────────────────────────────────────────────

def compute_outline(total_area, num_layers, aspect=1.0):
    """
    Return (w, h) such that auto-K at AUTO_K_UTIL gives exactly num_layers.
    Start from the DESIGN_UTIL target and nudge until the check passes.
    """
    base_area = total_area / (num_layers * DESIGN_UTIL)
    h = max(1, int(math.sqrt(base_area / aspect)))
    w = max(1, int(base_area / max(h, 1)))

    for _ in range(500):
        auto_k = math.ceil(total_area / (w * h * AUTO_K_UTIL))
        if auto_k == num_layers:
            return w, h
        elif auto_k < num_layers:
            h = max(1, h - 1)          # shrink → more layers needed
        else:
            h = h + 1                  # enlarge → fewer layers needed
        w = max(1, int(base_area / h))

    raise RuntimeError(f"Could not size outline for K={num_layers} "
                       f"(total={total_area}, last auto_k={auto_k})")


# ── Net generator ──────────────────────────────────────────────────────────────

def gen_nets(rng, all_names, logic_names, mem_names,
             num_nets, inter_frac=0.0, max_degree=6):
    """
    Generate nets with a realistic degree distribution.
    inter_frac fraction of nets connect at least one logic module to at least
    one memory module, driving inter-layer TSVs during optimisation.
    """
    nets = []
    for _ in range(num_nets):
        r = rng.random()
        if   r < 0.50: degree = 2
        elif r < 0.80: degree = 3
        elif r < 0.95: degree = 4
        else:          degree = rng.randint(5, max_degree)

        if mem_names and rng.random() < inter_frac:
            anchor  = rng.choice(logic_names)
            others  = rng.sample(mem_names, min(degree - 1, len(mem_names)))
            members = [anchor] + others
            if len(members) < 2:
                members = rng.sample(all_names, 2)
        else:
            members = rng.sample(all_names, min(degree, len(all_names)))

        nets.append(members)
    return nets


# ── Writers ────────────────────────────────────────────────────────────────────

def write_block(path, outline_w, outline_h, num_layers, modules):
    with open(path, 'w') as f:
        f.write(f"Outline: {outline_w} {outline_h}\n")
        f.write(f"NumBlocks: {len(modules)}\n")
        f.write(f"NumLayers: {num_layers}\n")
        f.write(f"NumTerminals: 0\n\n")
        for name, w, h in modules:
            f.write(f"{name:<10} {w:6} {h:6}\n")


def write_nets(path, nets):
    with open(path, 'w') as f:
        f.write(f"NumNets: {len(nets)}\n\n")
        for net in nets:
            f.write(f"NetDegree: {len(net)}\n")
            for m in net:
                f.write(f"{m}\n")


def summarise(name, modules, outline_w, outline_h, num_layers, nets, inter_frac):
    total = sum(w * h for _, w, h in modules)
    cap   = num_layers * outline_w * outline_h
    util  = 100.0 * total / cap
    logic = sum(1 for n, _, _ in modules if n.startswith("L"))
    mem   = sum(1 for n, _, _ in modules if not n.startswith("L"))
    print(f"  {name:<16}  N={len(modules):3d}  K={num_layers}"
          f"  logic={logic}  mem={mem}"
          f"  outline={outline_w}×{outline_h}"
          f"  total_area={total:,}"
          f"  capacity={cap:,}"
          f"  util={util:.1f}%"
          f"  nets={len(nets)}  inter_frac={inter_frac:.0%}")


# ── Benchmark builders ─────────────────────────────────────────────────────────

def make_n50_2L():
    """50 logic modules, 2 layers — academic MCNC-style tight 3D layout."""
    rng   = random.Random(101)
    mods  = [("L{:02d}".format(i + 1),) + lognormal_module(rng, 6000, 0.6)
             for i in range(50)]
    total = sum(w * h for _, w, h in mods)
    ow, oh = compute_outline(total, 2)
    names  = [n for n, _, _ in mods]
    nets   = gen_nets(rng, names, names, [], num_nets=100)
    write_block(f"{OUT_DIR}/n50_2L.block", ow, oh, 2, mods)
    write_nets( f"{OUT_DIR}/n50_2L.nets",  nets)
    summarise("n50_2L", mods, ow, oh, 2, nets, 0.0)


def make_n100_2L():
    """100 logic modules, 2 layers — larger academic benchmark."""
    rng   = random.Random(201)
    mods  = [("L{:03d}".format(i + 1),) + lognormal_module(rng, 6000, 0.6)
             for i in range(100)]
    total = sum(w * h for _, w, h in mods)
    ow, oh = compute_outline(total, 2)
    names  = [n for n, _, _ in mods]
    nets   = gen_nets(rng, names, names, [], num_nets=250)
    write_block(f"{OUT_DIR}/n100_2L.block", ow, oh, 2, mods)
    write_nets( f"{OUT_DIR}/n100_2L.nets",  nets)
    summarise("n100_2L", mods, ow, oh, 2, nets, 0.0)


def make_mem_logic_2L():
    """
    30 logic + 10 uniform memory banks, 2 layers.
    Models a logic die (bottom) + SRAM/cache tier (top).
    35% of nets bridge logic↔memory, generating inter-layer TSVs.
    """
    rng  = random.Random(301)
    logic = [("L{:02d}".format(i + 1),) + lognormal_module(rng, 3000, 0.5)
             for i in range(30)]
    mem   = [("M{:02d}".format(i + 1), 400, 600) for i in range(10)]
    mods  = logic + mem
    total = sum(w * h for _, w, h in mods)
    ow, oh = compute_outline(total, 2, aspect=1.0)
    lnames = [n for n, _, _ in logic]
    mnames = [n for n, _, _ in mem]
    names  = lnames + mnames
    nets   = gen_nets(rng, names, lnames, mnames,
                      num_nets=120, inter_frac=0.35)
    write_block(f"{OUT_DIR}/mem_logic_2L.block", ow, oh, 2, mods)
    write_nets( f"{OUT_DIR}/mem_logic_2L.nets",  nets)
    summarise("mem_logic_2L", mods, ow, oh, 2, nets, 0.35)


def make_soc_3L():
    """
    30 logic + 30 memory modules, 3 layers.
    Models a 3-tier SoC stack: base I/O+logic, compute, memory.
    40% of nets are logic↔memory (inter-layer), stressing TSV minimisation.
    """
    rng   = random.Random(401)
    logic = [("L{:02d}".format(i + 1),) + lognormal_module(rng, 4000, 0.6)
             for i in range(30)]
    mem   = [("M{:02d}".format(i + 1), 300, 400) for i in range(30)]
    mods  = logic + mem
    total = sum(w * h for _, w, h in mods)
    ow, oh = compute_outline(total, 3)
    lnames = [n for n, _, _ in logic]
    mnames = [n for n, _, _ in mem]
    names  = lnames + mnames
    nets   = gen_nets(rng, names, lnames, mnames,
                      num_nets=180, inter_frac=0.40)
    write_block(f"{OUT_DIR}/soc_3L.block", ow, oh, 3, mods)
    write_nets( f"{OUT_DIR}/soc_3L.nets",  nets)
    summarise("soc_3L", mods, ow, oh, 3, nets, 0.40)


def make_hbm_4L():
    """
    16 logic + 48 DRAM banks (16 per tier × 3 tiers), 4 layers.
    Models an HBM-style stack: base logic controller + 3 DRAM tiers.
    50% of nets connect logic to DRAM, maximising inter-layer stress.
    Memory modules are uniform (500×800) reflecting identical DRAM bank geometry.
    """
    rng   = random.Random(501)
    logic = [("L{:02d}".format(i + 1),) + lognormal_module(rng, 8000, 0.5)
             for i in range(16)]
    dram  = [("D{:02d}".format(i + 1), 500, 800) for i in range(48)]
    mods  = logic + dram
    total = sum(w * h for _, w, h in mods)
    ow, oh = compute_outline(total, 4)
    lnames = [n for n, _, _ in logic]
    dnames = [n for n, _, _ in dram]
    names  = lnames + dnames
    nets   = gen_nets(rng, names, lnames, dnames,
                      num_nets=200, inter_frac=0.50)
    write_block(f"{OUT_DIR}/hbm_4L.block", ow, oh, 4, mods)
    write_nets( f"{OUT_DIR}/hbm_4L.nets",  nets)
    summarise("hbm_4L", mods, ow, oh, 4, nets, 0.50)


# ── Entry point ────────────────────────────────────────────────────────────────

if __name__ == "__main__":
    print(f"Generating 3D benchmarks → {OUT_DIR}/\n")
    make_n50_2L()
    make_n100_2L()
    make_mem_logic_2L()
    make_soc_3L()
    make_hbm_4L()
    print(f"\nDone. Run with:  ./build/floorplanner {OUT_DIR} output_3d")

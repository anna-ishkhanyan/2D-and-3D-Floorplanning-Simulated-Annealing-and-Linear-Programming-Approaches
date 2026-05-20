# 3D Floorplanner — Modular VLSI Floorplanning Framework

A C++17 research framework for 3D VLSI floorplanning.  It compares two
topological representations (Sequence Pair and Sequence Triple) on standard
MCNC benchmarks and synthetic 3D stacked-die benchmarks, with a modular
constraint system that supports both soft-penalty and hard-feasibility modes.

---

## The problem

**Floorplanning** is an early stage of VLSI physical design.  Given a set of
rectangular circuit modules (logic blocks, memory banks, IP cores) and a
netlist describing which modules communicate with each other, the goal is to
assign every module a non-overlapping position such that the resulting layout
is compact, the wires connecting modules are short, and the design fits inside
a fixed outline rectangle.

**3D floorplanning** extends this to multi-layer stacked dies.  Modules are
placed on one of K silicon layers stacked vertically.  When two modules on
different layers belong to the same net, a **Through-Silicon Via (TSV)** is
needed to carry the signal between layers.  TSVs consume area and introduce
manufacturing cost, so minimising them is an explicit objective alongside
wirelength and footprint area.

The framework jointly optimises three physical quantities:

| Objective | Metric | Why it matters |
|-----------|--------|----------------|
| Footprint area | Bounding-box area across all layers | Determines die cost |
| Wirelength | Half-perimeter wirelength (HPWL) summed over all nets | Drives signal delay and power |
| TSV count | Inter-layer connections per net, summed over all nets | Determines 3D integration cost |

---

## What this framework does

The framework takes a benchmark in `.block` / `.nets` format, runs Simulated
Annealing over a chosen floorplan representation, and produces:

- a placement file (`.out`) with the x/y/layer coordinates of every module
- a summary CSV with quality metrics for every benchmark × representation run

Two representations are compared on every benchmark in the same SA loop, so
results are directly comparable.  Constraints — both soft penalty terms and hard
feasibility gates — are registered at runtime with no recompilation.

```
Input (.block + .nets)
        │
        ▼
   Parser → Problem (modules, nets, outline, layers)
        │
        ▼
  Representation (SP or ST)
  ┌─────────────────────────┐
  │  encode topology as     │
  │  permutation sequences  │
  └─────────────────────────┘
        │  applyRandomMove()
        ▼
     decode() → Placement (x, y, z per module)
        │
        ▼
   Evaluator
   ┌────────────────────────────────────────┐
   │  evaluate()  → weighted soft cost      │
   │  feasible()  → hard constraint check   │
   └────────────────────────────────────────┘
        │
        ▼
  Simulated Annealing
  accept / reject → repeat until cooled
        │
        ▼
  Best Placement → .out file + results_summary.csv
```

---

## Architecture

Representations, constraints, and the optimizer are fully decoupled.  Adding a
new constraint does not touch the representations or the SA loop; adding a new
representation does not touch the constraints.

```
include/
├── core/           Problem, Module, Net, Placement — plain data structs
├── representation/ Representation (abstract), SequencePair, SequenceTriple
├── constraint/     Constraint (abstract), six concrete constraints
├── evaluation/     Evaluator — aggregates constraints, exposes evaluate() + feasible()
├── algorithm/      Optimizer (abstract), SimulatedAnnealing
└── io/             Parser
```

### Constraint taxonomy

| Constraint | Type | Formula |
|------------|------|---------|
| `OutlineConstraint` | Soft | `bboxArea + 10 × overflow` |
| `WirelengthConstraint` | Soft | Sum of HPWL over all nets |
| `TSVConstraint` | Soft | Sum of `(distinct_layers − 1)` per net |
| `ThermalConstraint` | Soft | Sum of `z × module_area` per layer |
| `HardTSVConstraint` | Hard | `TSV_count ≤ max_tsv` |
| `CriticalWirelengthConstraint` | Hard | `max_net_HPWL ≤ max_critical_wirelength` |

Soft constraints contribute to the SA cost function.  Hard constraints contribute
zero to cost but are checked by `Evaluator::feasible()`, which the SA uses as a
rejection gate once the current state is feasible.

---

## Requirements

| Tool | Version |
|------|---------|
| C++ | C++17 |
| CMake | 3.16+ |
| Compiler | GCC 9, Clang 10, or Apple Clang 12 |
| Python | 3.8+ with pandas and matplotlib (plots only) |

---

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

---

## Run

### MCNC benchmarks

```bash
./build/floorplanner input_pa2 output_pa2
```

### Synthetic 3D benchmarks

Generate benchmark files once, then run:

```bash
python generate_3d_benchmarks.py
./build/floorplanner input_3d output_3d
```

For every `.block` file found, the program:

1. Parses the problem (modules, nets, outline dimensions).
2. Determines layer count — from the filename suffix (`_2L` / `_3L` / `_4L`),
   then `num_layers` in `config.txt`, then the auto-K formula.
3. Runs SA with Sequence Pair and with Sequence Triple independently.
4. Writes one `.out` placement file per representation.
5. Appends a row to `results_summary.csv` for each run.

### Experiment modes

**TSV weight sweep** — run each benchmark at multiple soft TSV weights to study
the area / TSV trade-off:

```
run_tsv_sweep = 1     # sweeps lambda_tsv over {0, 1, 10}
```

**Hard TSV constraint** — enforce an absolute upper bound on TSV count,
abstracting the N0 constraint from Lu et al. (2013):

```
use_hard_tsv = 1
max_tsv      = 50
```

**Critical wirelength constraint** — enforce an absolute upper bound on the
longest net, abstracting the L0 constraint from Lu et al. (2013):

```
use_critical_wirelength = 1
max_critical_wirelength = 5000
```

**Constraint sweep** — sweep the hard TSV bound over `{50, 100, 200, max_tsv}`:

```
use_hard_tsv         = 1
run_constraint_sweep = 1
```

---

## How it works

### Sequence Pair (SP)

A Sequence Pair is a pair of permutations (Γ+, Γ−) over the module indices.
Their relative ordering encodes geometric constraints:

- Module A appears before B in both Γ+ and Γ− → A is **left of** B
- A appears before B in Γ+ and after B in Γ− → A is **below** B

Given a Sequence Pair, a longest-path algorithm on the implied constraint DAG
recovers non-overlapping x and y coordinates in O(n²).

For 3D, each module also carries an explicit layer assignment stored as a
separate integer vector `layerOfModule_`.  The SP decode places modules within
their assigned layer; a dedicated SA move reassigns a module to a different layer.

**SA moves:** swap two positions in Γ+, swap two positions in Γ−, swap the same
pair in both (preserving a relative-order constraint), rotate a module 90°,
reassign a module's layer.

### Sequence Triple (ST)

A Sequence Triple uses three permutations (Γ1, Γ2, Γ3).  For each pair (A, B)
where A appears before B in Γ1, the relative positions of A and B in Γ2 and Γ3
determine the spatial relationship:

| Γ2 order | Γ3 order | Constraint |
|----------|----------|------------|
| A before B | — | **LEFT**: A is left of B (same layer) |
| B before A | A before B | **BELOW**: A is below B (same layer) |
| B before A | B before A | **LOWER-LAYER**: A is on a lower layer than B |

This directly encodes 3D topology in the permutation structure without a
separate layer vector.  The decode is a two-pass algorithm: first derive layer
assignments from the LOWER-LAYER constraints (topological sort of Γ1), then
apply LEFT and BELOW only for same-layer pairs.

**SA moves:** swap positions in Γ1, Γ2, or Γ3 individually, swap the same pair
in Γ1 and Γ2 together, rotate a module.

### Simulated Annealing

SA iterates: clone current state → apply a random move → decode → evaluate cost
→ accept or reject based on the Metropolis criterion.

```
accept if  ΔE < 0,  or  random() < exp(−ΔE / T)
```

Temperature cools geometrically each iteration until it drops below `endTemp`.

**Start temperature calibration** — before the main loop, 200 random moves are
sampled and the average cost delta is computed.  T₀ is set so that 80% of moves
are accepted at the start: `T₀ = −avgDelta / ln(0.80)`.  This scales
automatically with problem size.

**Hard outline enforcement** — once SA reaches a placement that fits inside the
outline, it never accepts a move that leaves the outline again.  During early
exploration the outline is a soft penalty term, so SA can escape local minima.
`bestCost` is initialised to infinity when the starting state is infeasible, so
only outline-feasible placements are ever recorded as best.

**Hard constraint enforcement (TSV, critical WL)** — `HardTSVConstraint` and
`CriticalWirelengthConstraint` follow the same lock-in strategy.  SA explores
freely while the current state violates a hard constraint.  Once the current
state becomes hard-feasible, any candidate that would re-violate the constraint
is rejected immediately.  If SA never finds a fully-feasible state, it returns
the best infeasible placement and marks `feasible = no` in the CSV.

### TSV counting

For each net, the TSV count contribution is `(distinct_layers − 1)` — the
minimum number of vertical connections needed to link all layer-crossings in
that net.  Summed over all nets, this is the total TSV count for the placement.

The **soft** `TSVConstraint` adds this value multiplied by `lambda_tsv` to the
cost.  The **hard** `HardTSVConstraint` checks whether the total is within a
user-specified bound and rejects placements that exceed it.

### Layer count selection

Priority order:

1. **Name suffix** — `_2L`, `_3L`, `_4L` in the filename sets the count directly.
2. **Config** — `num_layers > 0` forces that count for every benchmark.
3. **Auto-K** — `ceil(total_module_area / (outline_w × outline_h × target_utilization))`.

### Relation to Lu et al. (2013)

Lu et al. formulate 3D floorplanning with explicit TSV-count and critical-
wirelength constraints (TSV_count ≤ N0, max_net_wl ≤ L0) using MCNC benchmarks.

This framework abstracts the same idea in a representation-independent way.
The constraints are registered with the `Evaluator` as ordinary `Constraint`
objects; the SA enforcement mechanism is the same lock-in strategy used for
the outline.  The specific packing algorithm from the paper is not replicated —
only the constraint-driven experimental structure is abstracted.

---

## Output

### Placement file  (`<bench>_<SP|ST>[_w<wt>][_t<bound>].out`)

```
Representation SP
NumLayers 2
TSVWeight 10.0
FootprintWidth 728
FootprintHeight 896
FootprintArea 652288
TSVCount 40
Cost 935477
Layer 0 bbox=728x616 area=448448 modules=17
Layer 1 bbox=728x896 area=652288 modules=16
Modules
Module 0 name=bk1 x=616 y=0 z=0 w=336 h=133
...
```

### `results_summary.csv`

One row per benchmark × representation run.  Columns include benchmark name,
group (`MCNC` / `3D`), representation (`SP` / `ST`), layer count, module and
net counts, bounding-box dimensions and area, weighted cost, raw wirelength,
TSV count, TSV weight, outline satisfaction, runtime, hard-constraint flags
and bounds, max per-net HPWL, and overall feasibility.

---

## Plots

```bash
python scripts/plot_results.py output_pa2/results_summary.csv
```

Generated plots include SP vs ST comparisons for area, TSV count, and runtime,
an area-vs-TSV scatter plot, and per-benchmark sweep plots when sweep mode is
enabled.  All PNGs are written to the same directory as the CSV.

---

## config.txt reference

```
# Soft penalty weights
lambda_outline      = 1.0    # bounding-box area + outline overflow
lambda_wirelength   = 0.1    # total HPWL
lambda_tsv          = 10.0   # total TSV count
lambda_thermal      = 0.5    # layer-weighted thermal proxy

# SA behaviour
hard_outline        = 1      # 1 = lock outline once feasible, 0 = soft only
target_utilization  = 0.85   # used in auto-K layer count formula
num_layers          = 0      # 0 = auto; >0 = force this many layers

# Experiment modes
run_tsv_sweep            = 0   # sweep lambda_tsv over {0, 1, 10}
use_hard_tsv             = 0   # enable HardTSVConstraint
max_tsv                  = 999999
use_critical_wirelength  = 0   # enable CriticalWirelengthConstraint
max_critical_wirelength  = 1e18
run_constraint_sweep     = 0   # sweep max_tsv over {50, 100, 200, max_tsv}
```

---

## Extending the framework

### Add a soft constraint

1. Subclass `Constraint`, implement `name()` and `computePenalty()`.
2. Add the `.cpp` to `CMakeLists.txt`.
3. Add a `lambda_*` key to `config.txt`, parse it in `loadConfig()`, and
   register via `evaluator.addConstraint(...)` in `runBenchmark()`.

### Add a hard constraint

1. Subclass `Constraint`, return `true` from `isHard()`, implement
   `isSatisfied()`, and return `0.0` from `computePenalty()`.
2. Add the `.cpp` to `CMakeLists.txt`.
3. Register via `evaluator.addConstraint(std::make_shared<MyConstraint>(...), 0.0)`.
   SA enforces it automatically through `Evaluator::feasible()`.

### Add a representation

1. Subclass `Representation`, implement `initializeRandom`, `decode`,
   `applyRandomMove`, `clone`.
2. Add the source to `CMakeLists.txt`.
3. Add an entry to the `runs` vector in `runBenchmark()`.

---

## References

- Murata, H. et al. (1996). VLSI Module Placement Based on Rectangle-Packing by the Sequence-Pair. *IEEE TCAD*.
- Guo, P.-N. et al. (2003). Floorplanning for 3-D VLSI Design. *ACM TODAES*.
- Kirkpatrick, S. et al. (1983). Optimization by Simulated Annealing. *Science*.
- Lu et al. (2013). TSV-Aware 3D Floorplanning for Minimizing Critical Wire Length and TSV Count. *(Abstracted as modular hard constraints in this framework.)*

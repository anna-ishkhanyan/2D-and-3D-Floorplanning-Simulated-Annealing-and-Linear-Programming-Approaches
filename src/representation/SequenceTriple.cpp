#include "representation/SequenceTriple.hpp"
#include <algorithm>
#include <numeric>

// ── Helpers ───────────────────────────────────────────────────────────────────

static inline int effectiveW(const Problem& p, int id, bool rotated) {
    return rotated ? p.modules[id].height : p.modules[id].width;
}
static inline int effectiveH(const Problem& p, int id, bool rotated) {
    return rotated ? p.modules[id].width : p.modules[id].height;
}

// ── initializeRandom ──────────────────────────────────────────────────────────

void SequenceTriple::initializeRandom(const Problem& problem, std::mt19937& rng) {
    int n = static_cast<int>(problem.modules.size());
    numLayers_ = problem.numLayers;

    seq1_.resize(n); seq2_.resize(n); seq3_.resize(n);
    std::iota(seq1_.begin(), seq1_.end(), 0);
    std::iota(seq2_.begin(), seq2_.end(), 0);
    std::iota(seq3_.begin(), seq3_.end(), 0);
    std::shuffle(seq1_.begin(), seq1_.end(), rng);
    std::shuffle(seq2_.begin(), seq2_.end(), rng);
    std::shuffle(seq3_.begin(), seq3_.end(), rng);

    rotated_.resize(n);
    std::bernoulli_distribution flip(0.5);
    for (int i = 0; i < n; ++i)
        rotated_[i] = flip(rng);
}

// ── decode ────────────────────────────────────────────────────────────────────
//
// Academic Sequence Triple decode (Guo et al., 2003) — two-pass.
//
// For each ordered pair (A, B) where A appears before B in seq1_:
//
//   pos2[A] < pos2[B]                          → LEFT        (x, same layer)
//   pos2[A] > pos2[B]  AND  pos3[A] < pos3[B]  → BELOW       (y, same layer)
//   pos2[A] > pos2[B]  AND  pos3[A] > pos3[B]  → LOWER-LAYER (z only)
//
// LEFT and BELOW are strictly 2-D (within-layer) constraints: modules on
// different layers need no x/y separation.  Only same-layer pairs generate
// spatial constraints in Pass 2.
//
// Two-pass approach:
//   Pass 1 — compute layer assignments from the z-constraint DAG.
//   Pass 2 — for each pair, skip if layers differ; otherwise apply LEFT or
//             BELOW.  LOWER-LAYER pairs clamped to the same layer by the
//             K-layer limit receive a BELOW fallback to prevent overlap.

Placement SequenceTriple::decode(const Problem& problem) const {
    int n = static_cast<int>(problem.modules.size());
    Placement placement;
    placement.modules.resize(n);

    std::vector<int> pos1(n), pos2(n), pos3(n);
    for (int i = 0; i < n; ++i) {
        pos1[seq1_[i]] = i;
        pos2[seq2_[i]] = i;
        pos3[seq3_[i]] = i;
    }

    // Pass 1: layer assignment (seq1_ order = topological order of z-DAG)
    std::vector<int> lyr(n, 0);
    for (int idx = 0; idx < n; ++idx) {
        int B = seq1_[idx];
        for (int prevIdx = 0; prevIdx < idx; ++prevIdx) {
            int A = seq1_[prevIdx];
            if (pos2[A] > pos2[B] && pos3[A] > pos3[B]) {
                lyr[B] = std::max(lyr[B], lyr[A] + 1);
            }
        }
        lyr[B] = std::min(lyr[B], numLayers_ - 1);
    }

    // Pass 2: x/y coordinates — within-layer constraints only.
    // Cross-layer pairs (lyr[A] != lyr[B]) need no 2-D separation; skip them.
    std::vector<int> x(n, 0), y(n, 0);
    for (int idx = 0; idx < n; ++idx) {
        int B = seq1_[idx];
        for (int prevIdx = 0; prevIdx < idx; ++prevIdx) {
            int A = seq1_[prevIdx];
            if (lyr[A] != lyr[B]) continue;   // different layers: no x/y constraint
            if (pos2[A] < pos2[B]) {
                // LEFT: A is left of B (same layer)
                x[B] = std::max(x[B], x[A] + effectiveW(problem, A, rotated_[A]));
            } else if (pos3[A] < pos3[B]) {
                // BELOW: A is below B (same layer)
                y[B] = std::max(y[B], y[A] + effectiveH(problem, A, rotated_[A]));
            } else {
                // LOWER-LAYER pair clamped to same layer: BELOW fallback prevents overlap
                y[B] = std::max(y[B], y[A] + effectiveH(problem, A, rotated_[A]));
            }
        }
    }

    int globalMaxX = 0, globalMaxY = 0;
    for (int i = 0; i < n; ++i) {
        int w = effectiveW(problem, i, rotated_[i]);
        int h = effectiveH(problem, i, rotated_[i]);
        placement.modules[i] = {i, x[i], y[i], lyr[i], w, h};
        globalMaxX = std::max(globalMaxX, x[i] + w);
        globalMaxY = std::max(globalMaxY, y[i] + h);
    }

    placement.bboxWidth  = globalMaxX;
    placement.bboxHeight = globalMaxY;
    placement.bboxArea   = globalMaxX * globalMaxY;
    return placement;
}

// ── applyRandomMove ───────────────────────────────────────────────────────────
//
// Five move types:
//   0  swap two positions in seq1_
//   1  swap two positions in seq2_
//   2  swap two positions in seq3_  (flips BELOW↔LOWER-LAYER for crossing pairs)
//   3  swap the same index pair in both seq1_ and seq2_
//   4  toggle rotation of one module

void SequenceTriple::applyRandomMove(std::mt19937& rng) {
    int n = static_cast<int>(seq1_.size());
    if (n < 2) return;

    std::uniform_int_distribution<int> moveDist(0, 4);
    std::uniform_int_distribution<int> idxDist(0, n - 1);

    int moveType = moveDist(rng);

    if (moveType == 0) {
        int a = idxDist(rng), b;
        do { b = idxDist(rng); } while (b == a);
        std::swap(seq1_[a], seq1_[b]);

    } else if (moveType == 1) {
        int a = idxDist(rng), b;
        do { b = idxDist(rng); } while (b == a);
        std::swap(seq2_[a], seq2_[b]);

    } else if (moveType == 2) {
        int a = idxDist(rng), b;
        do { b = idxDist(rng); } while (b == a);
        std::swap(seq3_[a], seq3_[b]);

    } else if (moveType == 3) {
        int a = idxDist(rng), b;
        do { b = idxDist(rng); } while (b == a);
        std::swap(seq1_[a], seq1_[b]);
        std::swap(seq2_[a], seq2_[b]);

    } else {
        int idx = idxDist(rng);
        rotated_[idx] = !rotated_[idx];
    }
}

// ── clone ─────────────────────────────────────────────────────────────────────

std::unique_ptr<Representation> SequenceTriple::clone() const {
    return std::make_unique<SequenceTriple>(*this);
}

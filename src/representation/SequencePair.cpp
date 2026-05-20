#include "representation/SequencePair.hpp"
#include <algorithm>
#include <numeric>

// ── Helpers ──────────────────────────────────────────────────────────────────

static inline int effectiveW(const Problem& p, int id, bool rotated) {
    return rotated ? p.modules[id].height : p.modules[id].width;
}
static inline int effectiveH(const Problem& p, int id, bool rotated) {
    return rotated ? p.modules[id].width : p.modules[id].height;
}

// ── initializeRandom ─────────────────────────────────────────────────────────

void SequencePair::initializeRandom(const Problem& problem, std::mt19937& rng) {
    int n = static_cast<int>(problem.modules.size());

    pos_.resize(n);
    neg_.resize(n);
    std::iota(pos_.begin(), pos_.end(), 0);
    std::iota(neg_.begin(), neg_.end(), 0);
    std::shuffle(pos_.begin(), pos_.end(), rng);
    std::shuffle(neg_.begin(), neg_.end(), rng);

    numLayers_ = problem.numLayers;
    layerOfModule_.resize(n, 0);
    if (numLayers_ > 1) {
        std::uniform_int_distribution<int> layerDist(0, numLayers_ - 1);
        for (int i = 0; i < n; ++i)
            layerOfModule_[i] = layerDist(rng);
    }

    // Start with 50 % of modules randomly rotated to seed diverse orientations.
    rotated_.resize(n);
    std::bernoulli_distribution flip(0.5);
    for (int i = 0; i < n; ++i)
        rotated_[i] = flip(rng);
}

// ── decode ────────────────────────────────────────────────────────────────────
//
// Standard sequence-pair placement decoder.
//
// Convention (Murata et al.):
//   module A is LEFT-OF  module B  iff  posOf[A] < posOf[B]  AND  negOf[A] < negOf[B]
//   module A is BELOW    module B  iff  posOf[A] < posOf[B]  AND  negOf[B] < negOf[A]
//
// X pass: process in increasing posOf order.
//   For each module I, x[I] = max( x[J] + w[J] )
//   over all J with posOf[J] < posOf[I]  AND  negOf[J] < negOf[I]   (J left-of I)
//
// Y pass: process in increasing posOf order (same order, different condition).
//   For each module I, y[I] = max( y[J] + h[J] )
//   over all J with posOf[J] < posOf[I]  AND  negOf[I] < negOf[J]   (J below I)
//
// NOTE: the y pass uses the FLIPPED negOf condition compared to the x pass.
//       A previous implementation processed in reverse posOf order with the
//       wrong condition; that produced mirrored/overlapping placements.

Placement SequencePair::decode(const Problem& problem) const {
    int n = static_cast<int>(problem.modules.size());
    Placement placement;
    placement.modules.resize(n);

    // Build inverse position maps
    std::vector<int> posOf(n), negOf(n);
    for (int i = 0; i < n; ++i) {
        posOf[pos_[i]] = i;
        negOf[neg_[i]] = i;
    }

    // Group modules by layer
    std::vector<std::vector<int>> layerModules(numLayers_);
    for (int i = 0; i < n; ++i)
        layerModules[layerOfModule_[i]].push_back(i);

    int globalMaxX = 0, globalMaxY = 0;

    for (int layer = 0; layer < numLayers_; ++layer) {
        const auto& mods = layerModules[layer];
        if (mods.empty()) continue;

        // Sort this layer's modules by their position in pos_ (ascending)
        std::vector<int> sortedByPos = mods;
        std::sort(sortedByPos.begin(), sortedByPos.end(),
                  [&](int a, int b) { return posOf[a] < posOf[b]; });

        int m = static_cast<int>(sortedByPos.size());
        std::vector<int> x(n, 0), y(n, 0);

        // X pass: left-of constraint
        for (int i = 0; i < m; ++i) {
            int modI = sortedByPos[i];
            x[modI] = 0;
            for (int j = 0; j < i; ++j) {
                int modJ = sortedByPos[j];
                if (negOf[modJ] < negOf[modI]) {          // J is left-of I
                    int wJ = effectiveW(problem, modJ, rotated_[modJ]);
                    x[modI] = std::max(x[modI], x[modJ] + wJ);
                }
            }
        }

        // Y pass: below constraint (note flipped condition vs. X pass)
        for (int i = 0; i < m; ++i) {
            int modI = sortedByPos[i];
            y[modI] = 0;
            for (int j = 0; j < i; ++j) {
                int modJ = sortedByPos[j];
                if (negOf[modI] < negOf[modJ]) {          // J is below I
                    int hJ = effectiveH(problem, modJ, rotated_[modJ]);
                    y[modI] = std::max(y[modI], y[modJ] + hJ);
                }
            }
        }

        // Store placed modules and update bounding box
        for (int modId : mods) {
            int w = effectiveW(problem, modId, rotated_[modId]);
            int h = effectiveH(problem, modId, rotated_[modId]);
            placement.modules[modId] = {modId, x[modId], y[modId], layer, w, h};
            globalMaxX = std::max(globalMaxX, x[modId] + w);
            globalMaxY = std::max(globalMaxY, y[modId] + h);
        }
    }

    placement.bboxWidth  = globalMaxX;
    placement.bboxHeight = globalMaxY;
    placement.bboxArea   = globalMaxX * globalMaxY;
    return placement;
}

// ── applyRandomMove ──────────────────────────────────────────────────────────
//
// Four move types for single-layer problems (five if multi-layer):
//   0  swap two elements in pos_   only
//   1  swap two elements in neg_   only
//   2  swap the SAME pair in both  pos_ and neg_  (combined swap)
//   3  toggle rotation of one module
//   4  reassign layer of one module  (only when numLayers_ > 1)
//
// Move 2 is important: it swaps two modules' relative ordering in both
// sequences simultaneously, which directly flips their left-right ordering.

void SequencePair::applyRandomMove(std::mt19937& rng) {
    int n = static_cast<int>(pos_.size());
    if (n < 2) return;

    int numTypes = (numLayers_ > 1) ? 5 : 4;
    std::uniform_int_distribution<int> moveDist(0, numTypes - 1);
    std::uniform_int_distribution<int> idxDist(0, n - 1);

    int moveType = moveDist(rng);

    if (moveType == 0) {
        int a = idxDist(rng), b;
        do { b = idxDist(rng); } while (b == a);
        std::swap(pos_[a], pos_[b]);

    } else if (moveType == 1) {
        int a = idxDist(rng), b;
        do { b = idxDist(rng); } while (b == a);
        std::swap(neg_[a], neg_[b]);

    } else if (moveType == 2) {
        // Swap the same index pair in both sequences
        int a = idxDist(rng), b;
        do { b = idxDist(rng); } while (b == a);
        std::swap(pos_[a], pos_[b]);
        std::swap(neg_[a], neg_[b]);

    } else if (moveType == 3) {
        int idx = idxDist(rng);
        rotated_[idx] = !rotated_[idx];

    } else {
        // Change layer assignment
        int idx = idxDist(rng);
        std::uniform_int_distribution<int> layerDist(0, numLayers_ - 1);
        layerOfModule_[idx] = layerDist(rng);
    }
}

// ── clone ─────────────────────────────────────────────────────────────────────

std::unique_ptr<Representation> SequencePair::clone() const {
    return std::make_unique<SequencePair>(*this);
}

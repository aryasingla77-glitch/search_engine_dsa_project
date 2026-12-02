#include "ranker.h"
#include <cmath>
#include <algorithm>
#include <iostream>
#include <numeric>

// ── Graph Construction ─────────────────────────────────────────────────────────
// edges: vector of (source, destination) pairs representing hyperlinks.

void PageRanker::buildGraph(int numNodes, const std::vector<std::pair<int,int>>& edges) {
    numNodes_ = numNodes;
    inLinks_.resize(numNodes);
    outDegree_.resize(numNodes, 0);
    ranks_.resize(numNodes, 0.0);

    for (const auto& edge : edges) {
        int src = edge.first;
        int dst = edge.second;
        // Guard against out-of-range node IDs
        if (src >= 0 && src < numNodes && dst >= 0 && dst < numNodes && src != dst) {
            inLinks_[dst].push_back(src);
            outDegree_[src]++;
        }
    }

    std::cout << "[PageRank] Graph built: " << numNodes << " nodes, "
              << edges.size() << " edges.\n";
}

// ── Power Iteration ────────────────────────────────────────────────────────────
// Standard PageRank with dangling-node redistribution.
//
//   PR(i) = (1-d)/N  +  d * Σ_{j→i} PR(j)/out(j)  +  d * danglingSum/N
//
// Convergence criterion: L1 norm of rank difference < epsilon.

void PageRanker::compute(double dampingFactor, int maxIterations, double epsilon) {
    if (numNodes_ == 0) return;

    const double N = static_cast<double>(numNodes_);
    const double d = dampingFactor;

    // Initialise uniform ranks
    std::fill(ranks_.begin(), ranks_.end(), 1.0 / N);

    std::vector<double> newRanks(numNodes_, 0.0);

    std::cout << "[PageRank] Computing (d=" << d
              << ", maxIter=" << maxIterations
              << ", eps=" << epsilon << ")...\n";

    for (int iter = 1; iter <= maxIterations; ++iter) {
        // ---- Dangling node contribution ----
        double danglingSum = 0.0;
        for (int i = 0; i < numNodes_; ++i) {
            if (outDegree_[i] == 0) {
                danglingSum += ranks_[i];
            }
        }

        // ---- Compute new ranks ----
        for (int i = 0; i < numNodes_; ++i) {
            double inLinkSum = 0.0;
            for (int j : inLinks_[i]) {
                inLinkSum += ranks_[j] / static_cast<double>(outDegree_[j]);
            }
            newRanks[i] = (1.0 - d) / N + d * inLinkSum + d * danglingSum / N;
        }

        // ---- Check convergence (L1 norm) ----
        double diff = 0.0;
        for (int i = 0; i < numNodes_; ++i) {
            diff += std::abs(newRanks[i] - ranks_[i]);
        }

        ranks_.swap(newRanks);
        iterations_ = iter;

        if (diff < epsilon) {
            std::cout << "[PageRank] Converged after " << iter
                      << " iterations (L1 diff = " << diff << ").\n";
            break;
        }

        // Progress indicator every 10 iterations
        if (iter % 10 == 0) {
            std::cout << "[PageRank]   iteration " << iter
                      << "  L1 diff = " << diff << "\n";
        }
    }

    // ---- Track min / max for normalisation ----
    auto minIt = std::min_element(ranks_.begin(), ranks_.end());
    auto maxIt = std::max_element(ranks_.begin(), ranks_.end());
    minRank_ = *minIt;
    maxRank_ = *maxIt;

    std::cout << "[PageRank] Done. min=" << minRank_
              << "  max=" << maxRank_ << "\n";
}

// ── Accessors ──────────────────────────────────────────────────────────────────

double PageRanker::getRank(int nodeId) const {
    if (nodeId >= 0 && nodeId < numNodes_) {
        return ranks_[nodeId];
    }
    return 0.0;
}

double PageRanker::getMaxRank() const { return maxRank_; }
double PageRanker::getMinRank() const { return minRank_; }
int    PageRanker::iterations()  const { return iterations_; }

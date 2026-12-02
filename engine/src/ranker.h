#pragma once
#include <vector>
#include <unordered_map>

class PageRanker {
public:
    void buildGraph(int numNodes, const std::vector<std::pair<int,int>>& edges);
    void compute(double dampingFactor = 0.85, int maxIterations = 100, double epsilon = 1e-6);
    double getRank(int nodeId) const;
    double getMaxRank() const;
    double getMinRank() const;
    int iterations() const;

private:
    int numNodes_ = 0;
    int iterations_ = 0;
    std::vector<std::vector<int>> inLinks_;   // who links TO this node
    std::vector<int> outDegree_;              // how many outlinks from each node
    std::vector<double> ranks_;
    double maxRank_ = 0.0;
    double minRank_ = 0.0;
};

#pragma once
#include "indexer.h"
#include "ranker.h"
#include <string>
#include <vector>

struct SearchResult {
    int docId;
    std::string title;
    std::string url;
    std::string snippet;
    double tfidfScore;
    double pagerankScore;
    double finalScore;
};

class Searcher {
public:
    Searcher(const InvertedIndex& index, const PageRanker& ranker,
             double alpha = 0.6, double beta = 0.4);

    std::vector<SearchResult> search(const std::string& query, int topK = 20) const;

private:
    std::string makeSnippet(const std::string& text,
                            const std::vector<std::string>& queryTerms,
                            int maxLen = 250) const;

    const InvertedIndex& index_;
    const PageRanker& ranker_;
    double alpha_;
    double beta_;
};

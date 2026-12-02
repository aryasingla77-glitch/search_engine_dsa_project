#pragma once
#include "searcher.h"
#include <string>

class SearchServer {
public:
    SearchServer(const Searcher& searcher, const InvertedIndex& index,
                 const PageRanker& ranker, const std::string& staticDir);
    void start(const std::string& host, int port);

private:
    const Searcher& searcher_;
    const InvertedIndex& index_;
    const PageRanker& ranker_;
    std::string staticDir_;
};

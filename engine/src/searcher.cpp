#include "searcher.h"
#include <algorithm>
#include <unordered_map>
#include <cmath>
#include <cctype>

// ── Constructor ────────────────────────────────────────────────────────────────

Searcher::Searcher(const InvertedIndex& index, const PageRanker& ranker,
                   double alpha, double beta)
    : index_(index), ranker_(ranker), alpha_(alpha), beta_(beta) {}

// ── Search ─────────────────────────────────────────────────────────────────────
// 1. Tokenize query through the same pipeline as the indexer.
// 2. Union all posting lists, summing TF-IDF per document.
// 3. Min-max normalise TF-IDF and PageRank independently.
// 4. Combine:  finalScore = α·normTFIDF + β·normPageRank
// 5. Return top-K results sorted by finalScore descending.

std::vector<SearchResult> Searcher::search(const std::string& query, int topK) const {
    // Tokenize query with the same pipeline (lowercase → stop words → stem)
    std::vector<std::string> queryTerms = index_.tokenize(query);
    if (queryTerms.empty()) return {};

    // Aggregate TF-IDF scores across all query terms
    std::unordered_map<int, double> docScores;  // docId → summed TF-IDF
    for (const auto& term : queryTerms) {
        auto postings = index_.search(term);
        for (const auto& entry : postings) {
            docScores[entry.docId] += entry.tfidfScore;
        }
    }

    if (docScores.empty()) return {};

    // ---- Gather raw scores ----
    struct RawResult {
        int docId;
        double rawTfidf;
        double rawPagerank;
    };

    std::vector<RawResult> raw;
    raw.reserve(docScores.size());

    double minTfidf = 1e18, maxTfidf = -1e18;
    double minPR    = 1e18, maxPR    = -1e18;

    for (const auto& entry : docScores) {
        int docId = entry.first;
        double tfidf = entry.second;
        double pr = ranker_.getRank(docId);
        raw.push_back({docId, tfidf, pr});

        minTfidf = std::min(minTfidf, tfidf);
        maxTfidf = std::max(maxTfidf, tfidf);
        minPR    = std::min(minPR, pr);
        maxPR    = std::max(maxPR, pr);
    }

    double rangeTfidf = (maxTfidf - minTfidf > 1e-12) ? (maxTfidf - minTfidf) : 1.0;
    double rangePR    = (maxPR    - minPR    > 1e-12) ? (maxPR    - minPR)    : 1.0;

    // ---- Build results with normalised scores ----
    const auto& documents = index_.getDocuments();

    // Build a quick docId → index lookup (documents may not be contiguous)
    std::unordered_map<int, size_t> idToIdx;
    for (size_t i = 0; i < documents.size(); ++i) {
        idToIdx[documents[i].id] = i;
    }

    std::vector<SearchResult> results;
    results.reserve(raw.size());

    for (const auto& r : raw) {
        double normTfidf = (r.rawTfidf - minTfidf) / rangeTfidf;
        double normPR    = (r.rawPagerank - minPR)  / rangePR;
        double finalScore = alpha_ * normTfidf + beta_ * normPR;

        SearchResult sr;
        sr.docId        = r.docId;
        sr.tfidfScore   = normTfidf;
        sr.pagerankScore= normPR;
        sr.finalScore   = finalScore;

        auto it = idToIdx.find(r.docId);
        if (it != idToIdx.end()) {
            const Document& doc = documents[it->second];
            sr.title   = doc.title;
            sr.url     = doc.url;
            sr.snippet = makeSnippet(doc.text, queryTerms);
        } else {
            sr.title   = "Unknown";
            sr.url     = "";
            sr.snippet = "";
        }

        results.push_back(std::move(sr));
    }

    // Sort by finalScore descending
    std::sort(results.begin(), results.end(),
              [](const SearchResult& a, const SearchResult& b) {
                  return a.finalScore > b.finalScore;
              });

    // Trim to top-K
    if (static_cast<int>(results.size()) > topK) {
        results.resize(topK);
    }

    return results;
}

// ── Snippet Generator ──────────────────────────────────────────────────────────
// Finds the first occurrence of any query term in the raw text and extracts
// a window of approximately `maxLen` characters centred on that occurrence.

std::string Searcher::makeSnippet(const std::string& text,
                                   const std::vector<std::string>& queryTerms,
                                   int maxLen) const {
    if (text.empty()) return "";

    // Build a lowercase copy for matching
    std::string lower;
    lower.reserve(text.size());
    for (char c : text) {
        lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }

    // Find earliest occurrence of any query term
    size_t bestPos = std::string::npos;
    for (const auto& term : queryTerms) {
        size_t pos = lower.find(term);
        if (pos != std::string::npos && (bestPos == std::string::npos || pos < bestPos)) {
            bestPos = pos;
        }
    }

    // Fall back to the beginning if no term found literally
    if (bestPos == std::string::npos) {
        bestPos = 0;
    }

    // Compute window boundaries
    int halfWindow = maxLen / 2;
    int start = static_cast<int>(bestPos) - halfWindow;
    if (start < 0) start = 0;
    int end = start + maxLen;
    if (end > static_cast<int>(text.size())) {
        end = static_cast<int>(text.size());
        start = std::max(0, end - maxLen);
    }

    std::string snippet;
    if (start > 0) snippet += "...";
    snippet += text.substr(start, end - start);
    if (end < static_cast<int>(text.size())) snippet += "...";

    return snippet;
}

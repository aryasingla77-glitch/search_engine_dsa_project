#include "indexer.h"
#include <cmath>
#include <algorithm>
#include <iostream>
#include <sstream>
#include <cctype>

// ── Stop Words ─────────────────────────────────────────────────────────────────
// ~60 common English stop words filtered during tokenization.
const std::unordered_set<std::string> InvertedIndex::STOP_WORDS = {
    "the", "is", "at", "which", "on", "a", "an", "and", "or", "but",
    "in", "to", "for", "of", "with", "by", "from", "as", "into",
    "this", "that", "it", "its", "are", "was", "were", "be", "been",
    "being", "have", "has", "had", "do", "does", "did", "will", "would",
    "could", "should", "may", "might", "shall", "can", "not", "no",
    "also", "than", "then", "so", "if", "about", "up", "out", "some",
    "only", "other", "more", "very", "just", "because", "between",
    "through", "during", "before", "after", "above", "below", "each",
    "all", "both", "few", "most", "such", "own", "same", "how", "when",
    "where", "what", "who", "whom", "why"
};

// ── Helpers ────────────────────────────────────────────────────────────────────

std::string InvertedIndex::toLower(const std::string& s) const {
    std::string result;
    result.reserve(s.size());
    for (char c : s) {
        result.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return result;
}

bool InvertedIndex::isStopWord(const std::string& word) const {
    return STOP_WORDS.count(word) > 0;
}

// ── Simple Suffix Stemmer ──────────────────────────────────────────────────────
// Lightweight stemmer that strips common English suffixes.  Intentionally
// conservative – only strips when the remaining stem has >= 3 characters.

std::string InvertedIndex::simpleStem(const std::string& word) const {
    std::string w = word;
    size_t len = w.size();

    // -tion  →  replace with 't'  (e.g. "information" → "informat")
    if (len > 5 && w.substr(len - 4) == "tion") {
        std::string stem = w.substr(0, len - 4) + "t";
        if (stem.size() >= 3) return stem;
    }

    // -ness  (e.g. "happiness" → "happi")
    if (len > 5 && w.substr(len - 4) == "ness") {
        std::string stem = w.substr(0, len - 4);
        if (stem.size() >= 3) return stem;
    }

    // -ment  (e.g. "movement" → "move")
    // Note: "ment" itself is 4 chars so len > 5 guarantees stem >= 2; we
    //       double-check >= 3 anyway.
    if (len > 5 && w.substr(len - 4) == "ment") {
        std::string stem = w.substr(0, len - 4);
        if (stem.size() >= 3) return stem;
    }

    // -ing  with doubled-consonant handling  (e.g. "running" → "run")
    if (len > 5 && w.substr(len - 3) == "ing") {
        std::string stem = w.substr(0, len - 3);
        // Handle doubled final consonant: running → runn → run
        if (stem.size() >= 2 && stem.back() == stem[stem.size() - 2]) {
            std::string shortened = stem.substr(0, stem.size() - 1);
            if (shortened.size() >= 3) return shortened;
        }
        if (stem.size() >= 3) return stem;
    }

    // -ly  (e.g. "quickly" → "quick")
    if (len > 4 && w.substr(len - 2) == "ly") {
        std::string stem = w.substr(0, len - 2);
        if (stem.size() >= 3) return stem;
    }

    // -ed  (e.g. "played" → "play")
    if (len > 4 && w.substr(len - 2) == "ed") {
        std::string stem = w.substr(0, len - 2);
        // Handle doubled consonant: "stopped" → "stopp" → "stop"
        if (stem.size() >= 2 && stem.back() == stem[stem.size() - 2]) {
            std::string shortened = stem.substr(0, stem.size() - 1);
            if (shortened.size() >= 3) return shortened;
        }
        if (stem.size() >= 3) return stem;
    }

    // -s  but not -ss  (e.g. "cats" → "cat", but "glass" stays)
    if (len > 3 && w.back() == 's' && w[len - 2] != 's') {
        std::string stem = w.substr(0, len - 1);
        if (stem.size() >= 3) return stem;
    }

    return w;
}

// ── Tokenization ───────────────────────────────────────────────────────────────
// Splits on non-alphanumeric characters, lowercases, removes stop words, stems.

std::vector<std::string> InvertedIndex::tokenize(const std::string& text) const {
    std::vector<std::string> tokens;
    std::string current;

    for (char c : text) {
        if (std::isalnum(static_cast<unsigned char>(c))) {
            current.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        } else {
            if (!current.empty()) {
                if (!isStopWord(current)) {
                    tokens.push_back(simpleStem(current));
                }
                current.clear();
            }
        }
    }
    // Don't forget the last token
    if (!current.empty() && !isStopWord(current)) {
        tokens.push_back(simpleStem(current));
    }

    return tokens;
}

// ── Index Builder ──────────────────────────────────────────────────────────────

void InvertedIndex::buildFromDocuments(const std::vector<Document>& docs) {
    documents_ = docs;
    index_.clear();

    const int N = static_cast<int>(docs.size());
    if (N == 0) return;

    std::cout << "[Indexer] Building inverted index from " << N << " documents...\n";

    // ---- Phase 1: compute term frequencies per document ----
    // termDocFreq[term][docId] = raw count
    std::unordered_map<std::string, std::unordered_map<int, int>> termDocFreq;
    // docWordCounts[docId] = total token count (for TF denominator)
    std::unordered_map<int, int> docWordCounts;

    for (auto& doc : documents_) {
        std::string combined = doc.title + " " + doc.title + " " + doc.text;  // title weighted 2x
        std::vector<std::string> tokens = tokenize(combined);
        docWordCounts[doc.id] = static_cast<int>(tokens.size());
        doc.wordCount = static_cast<int>(tokens.size());

        for (const auto& token : tokens) {
            termDocFreq[token][doc.id]++;
        }
    }

    // ---- Phase 2: compute TF-IDF and build posting lists ----
    for (const auto& termEntry : termDocFreq) {
        const std::string& term = termEntry.first;
        const auto& docFreqs = termEntry.second;
        double idf = std::log(static_cast<double>(N) / static_cast<double>(docFreqs.size()));

        std::vector<PostingEntry> postings;
        postings.reserve(docFreqs.size());

        for (const auto& docEntry : docFreqs) {
            int docId = docEntry.first;
            int rawCount = docEntry.second;
            int totalWords = docWordCounts[docId];
            double tf = (totalWords > 0)
                ? static_cast<double>(rawCount) / static_cast<double>(totalWords)
                : 0.0;
            double tfidf = tf * idf;

            postings.push_back({docId, tfidf});
        }

        // Sort postings by TF-IDF descending for fast retrieval
        std::sort(postings.begin(), postings.end(),
                  [](const PostingEntry& a, const PostingEntry& b) {
                      return a.tfidfScore > b.tfidfScore;
                  });

        index_[term] = std::move(postings);
    }

    std::cout << "[Indexer] Done. " << index_.size() << " unique terms indexed.\n";
}

// ── Query Lookup ───────────────────────────────────────────────────────────────

std::vector<PostingEntry> InvertedIndex::search(const std::string& term) const {
    std::string processed = toLower(term);
    processed = simpleStem(processed);

    auto it = index_.find(processed);
    if (it != index_.end()) {
        return it->second;
    }
    return {};
}

// ── Accessors ──────────────────────────────────────────────────────────────────

size_t InvertedIndex::termCount() const { return index_.size(); }
size_t InvertedIndex::docCount() const  { return documents_.size(); }

const std::vector<Document>& InvertedIndex::getDocuments() const {
    return documents_;
}

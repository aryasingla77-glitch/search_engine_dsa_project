#pragma once
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>

struct Document {
    int id;
    std::string url;
    std::string title;
    std::string text;
    int wordCount = 0;
};

struct PostingEntry {
    int docId;
    double tfidfScore;
};

class InvertedIndex {
public:
    void buildFromDocuments(const std::vector<Document>& docs);
    std::vector<PostingEntry> search(const std::string& term) const;
    std::vector<std::string> tokenize(const std::string& text) const;
    size_t termCount() const;
    size_t docCount() const;
    const std::vector<Document>& getDocuments() const;

private:
    std::string toLower(const std::string& s) const;
    std::string simpleStem(const std::string& word) const;
    bool isStopWord(const std::string& word) const;

    std::unordered_map<std::string, std::vector<PostingEntry>> index_;
    std::vector<Document> documents_;
    static const std::unordered_set<std::string> STOP_WORDS;
};

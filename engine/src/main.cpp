// ╔══════════════════════════════════════════════════════════════════════════╗
// ║  Mini Search Engine — main.cpp                                          ║
// ║  Entry point: loads crawled data → builds index → computes PageRank     ║
// ║  → starts HTTP server serving the search API + web frontend.            ║
// ╚══════════════════════════════════════════════════════════════════════════╝

#include "indexer.h"
#include "ranker.h"
#include "searcher.h"
#include "server.h"

#include "../include/nlohmann/json.hpp"

#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include <chrono>

using json = nlohmann::json;

// ── Helpers ────────────────────────────────────────────────────────────────────

static std::string readFile(const std::string& path) {
    std::ifstream ifs(path);
    if (!ifs.is_open()) {
        std::cerr << "ERROR: Cannot open file: " << path << "\n";
        std::exit(1);
    }
    return std::string((std::istreambuf_iterator<char>(ifs)),
                        std::istreambuf_iterator<char>());
}

// ── Main ───────────────────────────────────────────────────────────────────────

int main() {
    std::cout << R"(
    ╔═══════════════════════════════════════════════════════╗
    ║           N E U R A L S E A R C H                    ║
    ║   Mini Search Engine — PageRank + TF-IDF             ║
    ╚═══════════════════════════════════════════════════════╝
    )" << "\n";

    auto totalStart = std::chrono::high_resolution_clock::now();

    // ---- Paths (relative to engine/ directory) ----
    const std::string docsPath     = "../crawler/data/documents.json";
    const std::string linksPath    = "../crawler/data/links.json";
    const std::string frontendDir  = "../frontend";

    // ══════════════════════════════════════════════════════════════════════════
    // Step 1: Load Documents
    // ══════════════════════════════════════════════════════════════════════════
    std::cout << "[1/4] Loading documents from " << docsPath << " ...\n";

    std::string docsContent = readFile(docsPath);
    json docsJson = json::parse(docsContent);

    std::vector<Document> documents;
    documents.reserve(docsJson.size());

    for (const auto& item : docsJson) {
        Document doc;
        doc.id    = item.value("id", 0);
        doc.url   = item.value("url", "");
        doc.title = item.value("title", "");
        doc.text  = item.value("text", "");
        documents.push_back(std::move(doc));
    }

    std::cout << "       Loaded " << documents.size() << " documents.\n\n";

    // ══════════════════════════════════════════════════════════════════════════
    // Step 2: Build Inverted Index
    // ══════════════════════════════════════════════════════════════════════════
    std::cout << "[2/4] Building inverted index...\n";
    auto idxStart = std::chrono::high_resolution_clock::now();

    InvertedIndex index;
    index.buildFromDocuments(documents);

    auto idxEnd = std::chrono::high_resolution_clock::now();
    double idxMs = std::chrono::duration<double, std::milli>(idxEnd - idxStart).count();
    std::cout << "       Index built in " << idxMs << " ms.\n\n";

    // ══════════════════════════════════════════════════════════════════════════
    // Step 3: Compute PageRank
    // ══════════════════════════════════════════════════════════════════════════
    std::cout << "[3/4] Computing PageRank...\n";
    auto prStart = std::chrono::high_resolution_clock::now();

    std::string linksContent = readFile(linksPath);
    json linksJson = json::parse(linksContent);

    int numDocs = linksJson.value("num_docs", 0);
    std::vector<std::pair<int,int>> edges;

    if (linksJson.contains("edges") && linksJson["edges"].is_array()) {
        for (const auto& edge : linksJson["edges"]) {
            if (edge.is_array() && edge.size() == 2) {
                edges.emplace_back(edge[0].get<int>(), edge[1].get<int>());
            }
        }
    }

    PageRanker ranker;
    ranker.buildGraph(numDocs, edges);
    ranker.compute(0.85, 100, 1e-6);

    auto prEnd = std::chrono::high_resolution_clock::now();
    double prMs = std::chrono::duration<double, std::milli>(prEnd - prStart).count();
    std::cout << "       PageRank computed in " << prMs << " ms.\n\n";

    // ══════════════════════════════════════════════════════════════════════════
    // Step 4: Start Search Server
    // ══════════════════════════════════════════════════════════════════════════
    auto totalEnd = std::chrono::high_resolution_clock::now();
    double totalMs = std::chrono::duration<double, std::milli>(totalEnd - totalStart).count();

    std::cout << "[4/4] Starting HTTP server...\n";
    std::cout << "       Total startup time: " << totalMs << " ms\n";
    std::cout << "       Documents: " << index.docCount() << "\n";
    std::cout << "       Unique terms: " << index.termCount() << "\n";
    std::cout << "       PageRank iterations: " << ranker.iterations() << "\n\n";

    Searcher searcher(index, ranker, 0.6, 0.4);
    SearchServer server(searcher, index, ranker, frontendDir);
    server.start("localhost", 8081);

    return 0;
}

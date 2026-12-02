#include "server.h"
#include "../include/minihttp.h"
#include "../include/nlohmann/json.hpp"
#include <chrono>
#include <iostream>

using json = nlohmann::json;

// ── Constructor ────────────────────────────────────────────────────────────────

SearchServer::SearchServer(const Searcher& searcher, const InvertedIndex& index,
                           const PageRanker& ranker, const std::string& staticDir)
    : searcher_(searcher), index_(index), ranker_(ranker), staticDir_(staticDir) {}

// ── Start Server ───────────────────────────────────────────────────────────────

void SearchServer::start(const std::string& host, int port) {
    minihttp::Server svr;

    // ---- Serve static frontend files ----
    svr.setStaticDir(staticDir_);

    // ── GET /api/search?q=<query> ──────────────────────────────────────────
    svr.Get("/api/search", [this](const minihttp::Request& req, minihttp::Response& res) {
        std::string query = req.getParam("q");
        if (query.empty()) {
            json err;
            err["error"] = "Missing query parameter 'q'";
            res.setContent(err.dump(), "application/json");
            return;
        }

        // Measure query time
        auto start = std::chrono::high_resolution_clock::now();
        auto results = searcher_.search(query, 20);
        auto end = std::chrono::high_resolution_clock::now();

        double timeMs = std::chrono::duration<double, std::milli>(end - start).count();

        // Build JSON response
        json jsonResults = json::array();
        for (const auto& r : results) {
            json item;
            item["docId"]         = r.docId;
            item["title"]         = r.title;
            item["url"]           = r.url;
            item["snippet"]       = r.snippet;
            item["tfidfScore"]    = std::round(r.tfidfScore   * 1000.0) / 1000.0;
            item["pagerankScore"] = std::round(r.pagerankScore * 1000.0) / 1000.0;
            item["finalScore"]    = std::round(r.finalScore    * 1000.0) / 1000.0;
            jsonResults.push_back(item);
        }

        json response;
        response["query"]       = query;
        response["resultCount"] = static_cast<int>(results.size());
        response["timeMs"]      = std::round(timeMs * 100.0) / 100.0;
        response["results"]     = jsonResults;

        res.setContent(response.dump(), "application/json");
        std::cout << "[Search] \"" << query << "\" -> "
                  << results.size() << " results in "
                  << timeMs << " ms\n";
    });

    // ── GET /api/stats ─────────────────────────────────────────────────────
    svr.Get("/api/stats", [this](const minihttp::Request&, minihttp::Response& res) {
        json stats;
        stats["totalDocuments"]     = static_cast<int>(index_.docCount());
        stats["uniqueTerms"]        = static_cast<int>(index_.termCount());
        stats["pagerankIterations"] = ranker_.iterations();
        res.setContent(stats.dump(), "application/json");
    });

    // ---- Start listening ----
    std::cout << "\n"
              << "======================================================\n"
              << "   NeuralSearch Engine is LIVE\n"
              << "   http://" << host << ":" << port << "\n"
              << "======================================================\n\n";

    svr.listen(host, port);
}

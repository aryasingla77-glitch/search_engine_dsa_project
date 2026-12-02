# NeuralSearch — Mini Search Engine (C++ + PageRank + TF-IDF)

A complete, from-scratch search engine built as a Data Structures & Algorithms project. It crawls a
Wikipedia corpus, builds an inverted index with TF‑IDF scoring, ranks documents with PageRank over the
hyperlink graph, and serves a clean web UI through a lightweight C++ HTTP server.

> **Corpus:** ~1,000 medical Wikipedia articles (BFS crawl seeded from `Medicine`)
> **Stack:** Python (crawler) · C++14 (engine) · HTML/CSS/JS (frontend)

---

## Table of Contents

- [Features](#features)
- [Architecture](#architecture)
- [Project Structure](#project-structure)
- [How It Works](#how-it-works)
  - [1. Crawling](#1-crawling)
  - [2. Inverted Index & TF-IDF](#2-inverted-index--tf-idf)
  - [3. PageRank](#3-pagerank)
  - [4. Hybrid Ranking](#4-hybrid-ranking)
- [Getting Started](#getting-started)
  - [Prerequisites](#prerequisites)
  - [Step 1 — Crawl the corpus](#step-1--crawl-the-corpus)
  - [Step 2 — Build the engine](#step-2--build-the-engine)
  - [Step 3 — Run](#step-3--run)
- [HTTP API](#http-api)
- [Data Format](#data-format)
- [DSA Concepts Demonstrated](#dsa-concepts-demonstrated)
- [Configuration](#configuration)
- [Tech Stack](#tech-stack)
- [License](#license)

---

## Features

- **Polite BFS web crawler** using the MediaWiki API with rate limiting, retry/backoff and redirect handling.
- **Inverted index** with ~60 English stop words and a lightweight suffix stemmer.
- **TF‑IDF scoring** with title weighting (title terms counted twice).
- **PageRank** via power iteration, including dangling-node redistribution and L1 convergence checks.
- **Hybrid ranking**: `finalScore = α · norm(TF-IDF) + β · norm(PageRank)` (default `0.6 / 0.4`).
- **Query snippets** centred on the first matching term.
- **REST API** (`/api/search`, `/api/stats`) with per-query latency reporting.
- **Responsive, dependency-free frontend** with live index statistics and sample queries.
- **Single-binary deployment** — one `.exe` serves both the API and the static frontend.

---

## Architecture

```
┌──────────────┐      documents.json / links.json      ┌──────────────────┐
│   crawler/   │ ────────────────────────────────────▶ │     engine/      │
│  crawler.py  │                                       │  C++14 binary    │
│ (MediaWiki)  │                                       │                  │
└──────────────┘                                       │  Indexer ──┐     │
                                                       │  PageRank ─┼─▶   │
┌──────────────┐        HTTP (localhost:8081)          │  Searcher ─┘     │
│  frontend/   │ ◀───────────────────────────────────▶ │  minihttp server │
│ HTML/CSS/JS  │      /api/search · /api/stats         └──────────────────┘
└──────────────┘
```

---

## Project Structure

```
search_engine_dsa_project/
├── crawler/
│   ├── crawler.py            # BFS Wikipedia crawler (MediaWiki API)
│   ├── requirements.txt      # Python dependencies
│   └── data/
│       ├── documents.json    # Crawled documents (id, url, title, text)
│       └── links.json        # Hyperlink graph (num_docs, url_to_id, edges)
│
├── engine/
│   ├── build.bat             # Windows build script (g++)
│   ├── search_engine.exe     # Prebuilt binary
│   ├── include/
│   │   ├── minihttp.h        # Minimal HTTP server
│   │   ├── httplib.h         # Header-only HTTP library
│   │   └── nlohmann/json.hpp # JSON for Modern C++
│   └── src/
│       ├── main.cpp          # Startup: load → index → rank → serve
│       ├── indexer.h/.cpp    # Tokenizer, stemmer, inverted index, TF-IDF
│       ├── ranker.h/.cpp     # PageRank (power iteration)
│       ├── searcher.h/.cpp   # Query processing, hybrid scoring, snippets
│       └── server.h/.cpp     # REST endpoints + static file serving
│
└── frontend/
    ├── index.html            # Landing + results views
    ├── style.css             # Styling
    └── app.js                # API calls, animations, UI state
```

---

## How It Works

### 1. Crawling

`crawler/crawler.py` performs a breadth-first crawl over English Wikipedia:

- Starts from the seed article **`Medicine`** and follows article links (namespace 0 only).
- Uses the MediaWiki API (`action=query&prop=extracts|links`) — no HTML scraping.
- Enforces a **1-second delay** between requests and retries `429` responses with exponential backoff
  (2s → 4s → 8s).
- Truncates each article to **10,000 characters** and caps the corpus at **1,000 articles**.
- Emits two files:
  - `documents.json` — array of `{ id, url, title, text }`
  - `links.json` — `{ num_docs, url_to_id, edges }` where each edge is `[src_id, dst_id]`

### 2. Inverted Index & TF-IDF

`engine/src/indexer.cpp` builds the index in two phases:

1. **Tokenise** each document: lowercase → split on non-alphanumeric characters → drop stop words →
   apply a conservative suffix stemmer (`-tion`, `-ness`, `-ment`, `-ing`, `-ly`, `-ed`, `-s`).
   The **title is included twice** to boost title matches.
2. **Score**: for each term compute

   ```
   tf(t, d)  = count(t, d) / |d|
   idf(t)    = ln(N / df(t))
   tfidf     = tf · idf
   ```

   Posting lists are stored as `term → [{ docId, tfidf }]`, sorted by descending score for fast retrieval.

### 3. PageRank

`engine/src/ranker.cpp` builds the link graph and runs power iteration:

```
PR(i) = (1 − d)/N + d · Σ_{j→i} PR(j)/out(j) + d · danglingSum/N
```

- Damping factor `d = 0.85`, up to `100` iterations, converges when the **L1 difference < 1e-6**.
- Dangling nodes (no out-links) redistribute their rank uniformly across the graph.
- Self-links and out-of-range node IDs are ignored.

### 4. Hybrid Ranking

`engine/src/searcher.cpp` combines both signals:

1. Tokenise the query with the **same pipeline** as indexing.
2. Union the posting lists of all query terms, summing TF‑IDF per document.
3. **Min-max normalise** TF‑IDF and PageRank independently over the candidate set.
4. Compute `finalScore = 0.6 · normTFIDF + 0.4 · normPageRank` and return the top 20 results.
5. Generate a ~250-character snippet around the first matching term.

---

## Getting Started

### Prerequisites

| Tool | Version |
|------|---------|
| Python | 3.8+ |
| g++ (MinGW-w64) | C++14 or newer |
| OS | Windows (build script); Linux/macOS build manually |

### Step 1 — Crawl the corpus

```bash
cd crawler
pip install -r requirements.txt
python crawler.py
```

This writes `crawler/data/documents.json` and `crawler/data/links.json`.
A pre-crawled dataset is already committed, so you can skip this step.

### Step 2 — Build the engine

**Windows:**

```bat
cd engine
build.bat
```

**Linux / macOS:**

```bash
cd engine
g++ -std=c++14 -Wall -O2 -Iinclude -o search_engine \
    src/main.cpp src/indexer.cpp src/ranker.cpp src/searcher.cpp src/server.cpp
```

> On Windows the build links `-lws2_32` for Winsock; on POSIX systems omit that flag.

### Step 3 — Run

Run the binary **from inside the `engine/` directory** — data and frontend paths are relative:

```bash
cd engine
./search_engine        # Windows: search_engine.exe
```

Then open **http://localhost:8081** in your browser.

Startup logs show document count, vocabulary size, PageRank iterations and total startup time.

---

## HTTP API

### `GET /api/search?q=<query>`

```json
{
  "query": "hypertension",
  "resultCount": 20,
  "timeMs": 0.42,
  "results": [
    {
      "docId": 17,
      "title": "Hypertension",
      "url": "https://en.wikipedia.org/wiki/Hypertension",
      "snippet": "...",
      "tfidfScore": 1.0,
      "pagerankScore": 0.83,
      "finalScore": 0.932
    }
  ]
}
```

### `GET /api/stats`

```json
{
  "totalDocuments": 1000,
  "uniqueTerms": 84213,
  "pagerankIterations": 37
}
```

---

## Data Format

**`documents.json`**

```json
[
  {
    "id": 0,
    "url": "https://en.wikipedia.org/wiki/Medicine",
    "title": "Medicine",
    "text": "Medicine is the science and practice of ..."
  }
]
```

**`links.json`**

```json
{
  "num_docs": 1000,
  "url_to_id": { "Medicine": 0, "Health": 1 },
  "edges": [[0, 1], [1, 0]]
}
```

---

## DSA Concepts Demonstrated

| Concept | Where |
|---------|-------|
| Graphs & adjacency lists | `ranker.cpp` — in-links and out-degree |
| BFS traversal | `crawler.py` — crawl frontier |
| Hash maps | `indexer.cpp` — term → postings |
| Inverted index | `indexer.cpp` |
| Sorting / top-K retrieval | posting lists, result ranking |
| String processing & tokenisation | `indexer.cpp` |
| Iterative numerical methods | PageRank power iteration |
| Normalisation | min-max scaling in `searcher.cpp` |

---

## Configuration

| Parameter | Location | Default |
|-----------|----------|---------|
| `MAX_ARTICLES` | `crawler.py` | 1000 |
| `SEED_ARTICLE` | `crawler.py` | `"Medicine"` |
| `REQUEST_DELAY` | `crawler.py` | 1.0 s |
| `MAX_TEXT_LENGTH` | `crawler.py` | 10,000 chars |
| Damping factor | `main.cpp` | 0.85 |
| Max PageRank iterations | `main.cpp` | 100 |
| Convergence epsilon | `main.cpp` | `1e-6` |
| Ranking weights (α, β) | `main.cpp` | 0.6 / 0.4 |
| Port | `main.cpp` | 8081 |

---

## Tech Stack

- **Crawler:** Python 3, `requests`
- **Engine:** C++14, [nlohmann/json](https://github.com/nlohmann/json), custom `minihttp` server
- **Frontend:** Vanilla HTML, CSS, JavaScript (no framework)

---

## License

This project is intended for educational use. Wikipedia content is licensed under
[CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/); respect Wikipedia's
[API terms of use](https://www.mediawiki.org/wiki/API:Etiquette) when crawling.

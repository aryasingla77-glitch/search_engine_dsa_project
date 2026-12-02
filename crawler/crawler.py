"""
Mini Search Engine - Fast Wikipedia Crawler (v3)
=================================================
Uses MediaWiki API via requests with proper rate limiting and retry logic.
"""

import json
import os
import sys
import time
import requests

# Fix Windows console encoding
if sys.platform == "win32":
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    sys.stderr.reconfigure(encoding="utf-8", errors="replace")

# ---------------------------------------------------------------------------
# Configuration
# ---------------------------------------------------------------------------
MAX_ARTICLES = 1000
SEED_ARTICLE = "Medicine"
MAX_TEXT_LENGTH = 10_000
TIMEOUT = 15
REQUEST_DELAY = 1.0  # 1 second between requests (Wikipedia rate limit friendly)

API_URL = "https://en.wikipedia.org/w/api.php"
DATA_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "data")


def fetch_article(title, session, max_retries=3):
    """Fetch article text and links. Retries on 429 with backoff."""
    params = {
        "action": "query",
        "titles": title,
        "prop": "extracts|links",
        "explaintext": True,
        "exlimit": 1,
        "pllimit": "max",
        "plnamespace": 0,
        "format": "json",
        "redirects": 1,
    }

    for attempt in range(max_retries):
        try:
            resp = session.get(API_URL, params=params, timeout=TIMEOUT)

            # Handle rate limiting with backoff
            if resp.status_code == 429:
                wait = 2 ** (attempt + 1)  # 2, 4, 8 seconds
                print(f"  Rate limited, waiting {wait}s...", flush=True)
                time.sleep(wait)
                continue

            resp.raise_for_status()
            data = resp.json()
        except requests.exceptions.HTTPError:
            if attempt < max_retries - 1:
                time.sleep(2 ** (attempt + 1))
                continue
            return None
        except Exception as e:
            print(f"  ERROR: {e}", flush=True)
            return None

        pages = data.get("query", {}).get("pages", {})
        if not pages:
            return None

        page = next(iter(pages.values()))
        if "missing" in page:
            return None

        real_title = page.get("title", title)
        text = (page.get("extract") or "")[:MAX_TEXT_LENGTH]
        links = [l["title"] for l in page.get("links", []) if "title" in l]

        return {
            "title": real_title,
            "text": text,
            "links": links,
        }

    return None


def crawl():
    """BFS crawl starting from SEED_ARTICLE."""
    session = requests.Session()
    session.headers.update({
        "User-Agent": "MiniSearchEngine/1.0 (student-project; contact@example.com)"
    })

    from collections import deque

    queue = deque([SEED_ARTICLE])
    visited = {SEED_ARTICLE}
    documents = []
    title_to_id = {}
    raw_links = {}
    next_id = 0
    skip_count = 0

    print(f"Starting BFS crawl from '{SEED_ARTICLE}' (target: {MAX_ARTICLES})", flush=True)
    print("=" * 60, flush=True)

    while queue and next_id < MAX_ARTICLES:
        title = queue.popleft()

        result = fetch_article(title, session)
        if result is None:
            skip_count += 1
            if skip_count > 200:
                print("Too many skips, stopping early.", flush=True)
                break
            continue

        real_title = result["title"]

        # Avoid duplicates from redirects
        if real_title in title_to_id:
            continue

        doc_id = next_id
        title_to_id[real_title] = doc_id
        next_id += 1

        documents.append({
            "id": doc_id,
            "url": f"https://en.wikipedia.org/wiki/{real_title.replace(' ', '_')}",
            "title": real_title,
            "text": result["text"],
        })

        raw_links[real_title] = result["links"]

        # Add unseen links to BFS queue
        for link_title in result["links"]:
            if link_title not in visited:
                visited.add(link_title)
                queue.append(link_title)

        print(f"[{next_id:3d}/{MAX_ARTICLES}] {real_title} ({len(result['text'])} chars, {len(result['links'])} links)", flush=True)

        # Rate limit - be polite to Wikipedia
        time.sleep(REQUEST_DELAY)

    # -------------------------------------------------------------------
    # Build edge list
    # -------------------------------------------------------------------
    print(f"\nBuilding link graph...", flush=True)
    edges = []
    for src_title, link_titles in raw_links.items():
        if src_title not in title_to_id:
            continue
        src_id = title_to_id[src_title]
        for dst_title in link_titles:
            if dst_title in title_to_id:
                edges.append([src_id, title_to_id[dst_title]])

    links_data = {
        "num_docs": len(documents),
        "url_to_id": title_to_id,
        "edges": edges,
    }

    # -------------------------------------------------------------------
    # Save output
    # -------------------------------------------------------------------
    os.makedirs(DATA_DIR, exist_ok=True)

    docs_path = os.path.join(DATA_DIR, "documents.json")
    links_path = os.path.join(DATA_DIR, "links.json")

    with open(docs_path, "w", encoding="utf-8") as f:
        json.dump(documents, f, ensure_ascii=False, indent=2)
    print(f"Saved {len(documents)} documents -> {docs_path}", flush=True)

    with open(links_path, "w", encoding="utf-8") as f:
        json.dump(links_data, f, ensure_ascii=False, indent=2)
    print(f"Saved {len(edges)} edges -> {links_path}", flush=True)

    print("\nCrawl complete!", flush=True)


if __name__ == "__main__":
    crawl()

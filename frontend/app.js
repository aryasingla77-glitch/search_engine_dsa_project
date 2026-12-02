/* ═══════════════════════════════════════════════════════════════════════════
   NeuralSearch — Frontend Application Logic
   ═══════════════════════════════════════════════════════════════════════════ */

(function () {
  'use strict';

  // ── DOM References ─────────────────────────────────────────────────────────
  const landingView       = document.getElementById('landing-view');
  const resultsView       = document.getElementById('results-view');

  const landingForm       = document.getElementById('landing-search-form');
  const landingInput      = document.getElementById('landing-search-input');
  const resultsForm       = document.getElementById('results-search-form');
  const resultsInput      = document.getElementById('results-search-input');

  const resultsLogoLink   = document.getElementById('results-logo-link');
  const resultsCountEl    = document.getElementById('results-count');
  const resultsTimeEl     = document.getElementById('results-time');
  const resultsList       = document.getElementById('results-list');
  const loadingSpinner    = document.getElementById('loading-spinner');
  const noResults         = document.getElementById('no-results');

  const sortControls      = document.getElementById('sort-controls');
  const sortButtons       = document.querySelectorAll('.sort-btn');
  const queryChips        = document.querySelectorAll('.query-chip');

  const statDocuments     = document.getElementById('stat-documents');
  const statTerms         = document.getElementById('stat-terms');
  const statStatus        = document.getElementById('stat-status');

  // ── API Base & Client State ────────────────────────────────────────────────
  const API_BASE = '';  // Same origin — served by C++ backend
  const counterAnimations = new WeakMap();

  let currentResults = [];
  let currentQuery   = '';
  let currentSort    = 'combined';

  // ── Utility: Animated Counter ──────────────────────────────────────────────
  function animateCounter(element, target, duration = 900) {
    const numericTarget = Number(target) || 0;
    const start = Number(element.dataset.current) || 0;

    const activeFrame = counterAnimations.get(element);
    if (activeFrame) {
      cancelAnimationFrame(activeFrame);
    }

    if (start === numericTarget) {
      element.dataset.current = String(numericTarget);
      element.textContent = numericTarget.toLocaleString();
      return;
    }

    const startTime = performance.now();

    function tick(now) {
      const elapsed = now - startTime;
      const progress = Math.min(elapsed / duration, 1);
      const eased = 1 - Math.pow(1 - progress, 3);
      const current = Math.round(start + (numericTarget - start) * eased);

      element.dataset.current = String(current);
      element.textContent = current.toLocaleString();

      if (progress < 1) {
        counterAnimations.set(element, requestAnimationFrame(tick));
      } else {
        counterAnimations.delete(element);
      }
    }

    counterAnimations.set(element, requestAnimationFrame(tick));
  }

  // ── Fetch Engine Stats ─────────────────────────────────────────────────────
  async function fetchStats() {
    try {
      const res = await fetch(`${API_BASE}/api/stats`);
      if (!res.ok) throw new Error(res.statusText);
      const data = await res.json();

      animateCounter(statDocuments, data.totalDocuments);
      statDocuments.dataset.target = String(data.totalDocuments);

      animateCounter(statTerms, data.uniqueTerms);
      statTerms.dataset.target = String(data.uniqueTerms);

      statStatus.textContent = 'Online';
      statStatus.className = 'stat-status stat-status--online';
    } catch {
      statStatus.textContent = 'Offline';
      statStatus.className = 'stat-status stat-status--offline';
    }
  }

  // ── Escaping & Safe Multi-Term Highlighting ────────────────────────────────
  const HTML_ESCAPE_MAP = {
    '&': '&amp;',
    '<': '&lt;',
    '>': '&gt;',
    '"': '&quot;',
    "'": '&#39;'
  };

  function escapeHtml(str) {
    return String(str == null ? '' : str).replace(/[&<>"']/g, (ch) => HTML_ESCAPE_MAP[ch]);
  }

  function escapeRegex(str) {
    return str.replace(/[.*+?^${}()|[\]\\]/g, '\\$&');
  }

  function sanitizeUrl(url) {
    const raw = String(url == null ? '' : url).trim();
    if (/^https?:\/\//i.test(raw)) return raw;
    return '#';
  }

  function highlightSnippet(snippet, query) {
    if (!snippet) return '';
    const terms = Array.from(
      new Set(
        String(query == null ? '' : query)
          .trim()
          .toLowerCase()
          .split(/\s+/)
          .filter(Boolean)
      )
    ).sort((a, b) => b.length - a.length);

    if (terms.length === 0) {
      return escapeHtml(snippet);
    }

    // Match all terms in a single pass on raw text before HTML escaping
    const pattern = terms.map((term) => `${escapeRegex(term)}[a-z]*`).join('|');
    const regex = new RegExp(`(${pattern})`, 'gi');

    let output = '';
    let lastIndex = 0;
    let match;

    while ((match = regex.exec(snippet)) !== null) {
      if (match.index > lastIndex) {
        output += escapeHtml(snippet.slice(lastIndex, match.index));
      }
      output += `<mark>${escapeHtml(match[0])}</mark>`;
      lastIndex = regex.lastIndex;

      if (match[0].length === 0) {
        regex.lastIndex += 1;
      }
    }

    if (lastIndex < snippet.length) {
      output += escapeHtml(snippet.slice(lastIndex));
    }

    return output;
  }

  // ── Sorting & Rendering ────────────────────────────────────────────────────
  function getSortedResults(results, sortMode) {
    const copy = results.slice();
    copy.sort((a, b) => {
      if (sortMode === 'tfidf') {
        return (b.tfidfScore - a.tfidfScore) || (b.finalScore - a.finalScore);
      }
      if (sortMode === 'pagerank') {
        return (b.pagerankScore - a.pagerankScore) || (b.finalScore - a.finalScore);
      }
      return (b.finalScore - a.finalScore) || (b.tfidfScore - a.tfidfScore);
    });
    return copy;
  }

  function updateSortButtons(activeSort) {
    sortButtons.forEach((btn) => {
      const isActive = btn.dataset.sort === activeSort;
      btn.classList.toggle('sort-btn--active', isActive);
      btn.setAttribute('aria-pressed', isActive ? 'true' : 'false');
    });
  }

  function renderResultsList() {
    resultsList.innerHTML = '';
    const ordered = getSortedResults(currentResults, currentSort);
    ordered.forEach((result) => {
      resultsList.appendChild(createResultCard(result, currentQuery));
    });
  }

  // ── Perform Search ─────────────────────────────────────────────────────────
  async function performSearch(query) {
    const trimmed = query.trim();
    if (!trimmed) return;

    showResultsView();
    resultsInput.value = trimmed;

    resultsList.innerHTML = '';
    noResults.hidden = true;
    sortControls.hidden = true;
    loadingSpinner.hidden = false;
    resultsCountEl.textContent = '';
    resultsTimeEl.textContent = '';

    try {
      const res = await fetch(`${API_BASE}/api/search?q=${encodeURIComponent(trimmed)}`);
      if (!res.ok) throw new Error(res.statusText);
      const data = await res.json();

      loadingSpinner.hidden = true;

      currentQuery = trimmed;
      currentResults = Array.isArray(data.results) ? data.results.slice() : [];

      if (currentResults.length === 0) {
        noResults.hidden = false;
        resultsCountEl.textContent = '0 results';
        resultsTimeEl.textContent = data.timeMs != null ? `${data.timeMs} ms` : '';
        return;
      }

      const count = typeof data.resultCount === 'number' ? data.resultCount : currentResults.length;
      resultsCountEl.textContent = `${count} result${count !== 1 ? 's' : ''}`;
      resultsTimeEl.textContent = `${data.timeMs} ms`;

      sortControls.hidden = false;
      updateSortButtons(currentSort);
      renderResultsList();
    } catch {
      loadingSpinner.hidden = true;
      sortControls.hidden = true;
      resultsList.innerHTML = `
        <div class="no-results">
          <h3 class="no-results-title">Backend Unavailable</h3>
          <p class="no-results-text">Could not reach the C++ search engine API. Ensure the backend server is running.</p>
        </div>`;
    }
  }

  // ── Create a Result Card ───────────────────────────────────────────────────
  function clampPct(score) {
    const num = Number(score) || 0;
    return Math.max(0, Math.min(100, Math.round(num * 100)));
  }

  function createResultCard(result, query) {
    const card = document.createElement('article');
    card.className = 'result-card';

    const tfidfScore    = Number(result.tfidfScore) || 0;
    const pagerankScore = Number(result.pagerankScore) || 0;
    const finalScore    = Number(result.finalScore) || 0;

    const tfidfPct      = clampPct(tfidfScore);
    const prPct         = clampPct(pagerankScore);
    const safeUrl       = sanitizeUrl(result.url);
    const highlighted   = highlightSnippet(result.snippet, query);

    card.innerHTML = `
      <h2 class="result-title">
        <a href="${escapeHtml(safeUrl)}" target="_blank" rel="noopener noreferrer">${escapeHtml(result.title)}</a>
      </h2>
      <div class="result-url">${escapeHtml(result.url)}</div>
      <p class="result-snippet">${highlighted}</p>
      <div class="score-breakdown">
        <div class="score-item">
          <span class="score-label">TF-IDF</span>
          <div class="score-bar-container">
            <div class="score-bar score-bar--tfidf" style="width: ${tfidfPct}%"></div>
          </div>
          <span class="score-value">${tfidfScore.toFixed(3)}</span>
        </div>
        <div class="score-item">
          <span class="score-label">PageRank</span>
          <div class="score-bar-container">
            <div class="score-bar score-bar--pagerank" style="width: ${prPct}%"></div>
          </div>
          <span class="score-value">${pagerankScore.toFixed(3)}</span>
        </div>
        <div class="score-final">
          <span class="score-label">Score</span>
          <span class="score-value">${finalScore.toFixed(3)}</span>
        </div>
      </div>
    `;

    return card;
  }

  // ── View Transitions ───────────────────────────────────────────────────────
  function showResultsView() {
    landingView.classList.remove('view--active');
    landingView.style.display = 'none';
    resultsView.classList.add('view--active');
    resultsView.style.display = 'flex';
    void resultsView.offsetWidth;
    resultsView.style.opacity = '1';
  }

  function showLandingView() {
    resultsView.classList.remove('view--active');
    resultsView.style.display = 'none';
    resultsView.style.opacity = '0';
    landingView.classList.add('view--active');
    landingView.style.display = 'flex';
    landingView.style.opacity = '1';

    currentResults = [];
    currentQuery = '';
    currentSort = 'combined';
    updateSortButtons(currentSort);

    resultsList.innerHTML = '';
    noResults.hidden = true;
    sortControls.hidden = true;
    loadingSpinner.hidden = true;
    resultsCountEl.textContent = '';
    resultsTimeEl.textContent = '';
    landingInput.value = '';
    landingInput.focus();
  }

  // ── Event Listeners ────────────────────────────────────────────────────────
  landingForm.addEventListener('submit', (e) => {
    e.preventDefault();
    performSearch(landingInput.value);
  });

  resultsForm.addEventListener('submit', (e) => {
    e.preventDefault();
    performSearch(resultsInput.value);
  });

  resultsLogoLink.addEventListener('click', (e) => {
    e.preventDefault();
    showLandingView();
  });

  queryChips.forEach((chip) => {
    chip.addEventListener('click', () => {
      const q = chip.dataset.query || '';
      if (!q) return;
      landingInput.value = q;
      performSearch(q);
    });
  });

  sortButtons.forEach((btn) => {
    btn.addEventListener('click', () => {
      const nextSort = btn.dataset.sort;
      if (!nextSort || nextSort === currentSort) return;
      currentSort = nextSort;
      updateSortButtons(currentSort);
      if (currentResults.length > 0) {
        renderResultsList();
      }
    });
  });

  document.addEventListener('keydown', (e) => {
    const tag = document.activeElement ? document.activeElement.tagName : '';
    if (e.key === '/' && tag !== 'INPUT' && tag !== 'TEXTAREA') {
      e.preventDefault();
      if (resultsView.classList.contains('view--active')) {
        resultsInput.focus();
      } else {
        landingInput.focus();
      }
    }
  });

  // ── Initialize ─────────────────────────────────────────────────────────────
  fetchStats();

  setInterval(() => {
    if (statStatus.textContent === 'Offline') {
      fetchStats();
    }
  }, 5000);

})();

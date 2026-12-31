(() => {
  'use strict';
  const $ = (selector) => document.querySelector(selector);
  const lang = document.documentElement.lang;
  const labels = document.body.dataset;
  const field = $('#search');
  const results = $('#search-results');
  const menu = $('.menu');
  const mobile = window.matchMedia('(max-width: 820px)');
  const resizeMenu = () => { menu.open = !mobile.matches; };
  resizeMenu();
  mobile.addEventListener('change', resizeMenu);

  // Keep file:// usable and let an explicit page URL always win. Only return
  // visitors opening the English root use a previously selected preference.
  const alternate = $('a[rel="alternate"]');
  const storageKey = 'mathot.docs.language.v1';
  try {
    if (lang === 'en' && $('.home') && location.pathname.endsWith('/') &&
        !location.search && !location.hash && localStorage.getItem(storageKey) === 'tr') {
      location.replace(alternate.href);
      return;
    }
  } catch (_) { /* Storage is optional. */ }
  alternate.addEventListener('click', () => {
    try { localStorage.setItem(storageKey, alternate.lang); } catch (_) { /* Private browsing. */ }
  });

  // Turkish dotted and dotless I need to match ASCII keyboards as well.
  const fold = str => str.normalize('NFC').toLocaleLowerCase(lang)
    .replace(/ı/g, 'i').normalize('NFD').replace(/[\u0300-\u036f]/g, '')
    .replace(/studyo/g, 'studio');
  const base = document.querySelector('link[hreflang="' + lang + '"]').href;
  const index = (window.MATHOT_SEARCH_INDEX || []).map(item => ({
    ...item,
    key: fold(item.title),
    full: fold(item.title + ' ' + item.summary + ' ' + item.text)
  }));
  function search() {
    const query = fold(field.value.trim());
    results.replaceChildren();
    results.hidden = !query;
    if (!query) return;
    const words = query.split(/\s+/);
    const hits = index.filter(item => words.every(word => item.full.includes(word)));
    const rank = item => (item.key.includes(query) ? 2 : 0) +
      words.filter(word => item.key.includes(word)).length / words.length;
    hits.sort((a, b) => rank(b) - rank(a));
    if (!hits.length) results.textContent = results.dataset.empty;
    for (const hit of hits) {
      const a = document.createElement('a');
      a.href = new URL(hit.url, base);
      const title = document.createElement('strong');
      title.textContent = hit.title;
      const summary = document.createElement('small');
      summary.textContent = hit.summary;
      a.append(title, summary);
      results.append(a);
    }
  }
  field.addEventListener('input', search);
  field.addEventListener('focus', search);
  document.addEventListener('focusin', event => {
    if (!event.target.closest('.search')) results.hidden = true;
  });
  document.addEventListener('click', event => {
    if (!event.target.closest('.search')) results.hidden = true;
  });
  document.addEventListener('keydown', event => {
    if (event.altKey || event.ctrlKey || event.metaKey || event.isComposing) return;
    if (event.key === '/' && !event.target.closest('textarea, input, [contenteditable]')) {
      event.preventDefault();
      field.focus();
      field.select();
    } else if (event.target.closest('.search')) {
      if (event.key === 'Escape') {
        field.value = '';
        field.focus();
        search();
      } else if (!results.hidden && event.key === 'Enter' && event.target === field) {
        results.querySelector('a')?.click();
      } else if (event.key === 'ArrowDown' || event.key === 'ArrowUp') {
        event.preventDefault();
        results.hidden = !field.value.trim();
        const links = [field, ...results.querySelectorAll('a')];
        const next = links.indexOf(event.target) + (event.key === 'ArrowDown' ? 1 : -1);
        links[(next + links.length) % links.length].focus();
      }
    }
  });

  for (const code of document.querySelectorAll('pre > code:not(.lang-text):not(.lang-mermaid)')) {
    const panel = document.createElement('div');
    panel.className = 'snippet';
    const pre = code.parentElement;
    pre.before(panel);
    const button = document.createElement('button');
    button.type = 'button';
    button.textContent = labels.copy;
    button.setAttribute('aria-live', 'polite');
    panel.append(pre, button);
    let reset;
    button.addEventListener('click', async () => {
      try {
        await navigator.clipboard.writeText(code.textContent);
        button.textContent = labels.copied;
      } catch (_) {
        const range = document.createRange();
        range.selectNodeContents(code);
        const selection = window.getSelection();
        selection.removeAllRanges();
        selection.addRange(range);
        button.textContent = labels.fallback;
      }
      clearTimeout(reset);
      reset = setTimeout(() => { button.textContent = labels.copy; }, 2200);
    });
  }
})();

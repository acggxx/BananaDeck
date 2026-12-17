(() => {
  'use strict';

  /* ---- sample palette (the fixed theme furniture around samples stays neutral) ---- */
  const themeButtons = [...document.querySelectorAll('[data-set-theme]')];
  const THEME_KEY = 'bananadeck-review-theme-v01';

  function setTheme(name, persist = true) {
    if (!themeButtons.some(button => button.dataset.setTheme === name)) return;
    document.body.dataset.reviewTheme = name;
    themeButtons.forEach(button => {
      button.setAttribute('aria-pressed', String(button.dataset.setTheme === name));
    });
    if (persist) {
      try { localStorage.setItem(THEME_KEY, name); } catch (_) { /* file:// may deny storage */ }
    }
  }

  themeButtons.forEach(button => {
    button.addEventListener('click', () => setTheme(button.dataset.setTheme));
  });

  let savedTheme = null;
  try { savedTheme = localStorage.getItem(THEME_KEY); } catch (_) {}
  const requestedTheme = new URLSearchParams(location.search).get('theme');
  setTheme(requestedTheme || savedTheme || document.body.dataset.reviewTheme || 'pink', false);

  /* ---- bottom-screen layout selector ---- */
  const tabs = [...document.querySelectorAll('[data-wire-tab]')];
  const panes = [...document.querySelectorAll('[data-wire-pane]')];

  function selectPane(key, focus = false) {
    const active = tabs.find(tab => tab.dataset.wireTab === key);
    if (!active) return;
    tabs.forEach(tab => {
      const selected = tab === active;
      tab.setAttribute('aria-selected', String(selected));
      tab.tabIndex = selected ? 0 : -1;
      if (selected && focus) tab.focus();
    });
    panes.forEach(pane => { pane.hidden = pane.dataset.wirePane !== key; });
  }

  tabs.forEach((tab, index) => {
    tab.addEventListener('click', () => selectPane(tab.dataset.wireTab));
    tab.addEventListener('keydown', event => {
      if (event.key !== 'ArrowLeft' && event.key !== 'ArrowRight') return;
      event.preventDefault();
      const offset = event.key === 'ArrowRight' ? 1 : -1;
      const next = tabs[(index + offset + tabs.length) % tabs.length];
      selectPane(next.dataset.wireTab, true);
    });
  });

  const initialTab = tabs.find(tab => tab.getAttribute('aria-selected') === 'true');
  selectPane(initialTab ? initialTab.dataset.wireTab : 'overview');

  /* ---- copy-to-clipboard for the feedback template ---- */
  const copyButton = document.getElementById('copy-template');
  const template = document.getElementById('comment-template');
  if (copyButton && template) {
    const label = copyButton.textContent;
    copyButton.addEventListener('click', async () => {
      const text = template.textContent.trim();
      let copied = false;
      try {
        if (navigator.clipboard && navigator.clipboard.writeText) {
          await navigator.clipboard.writeText(text);
          copied = true;
        }
      } catch (_) {
        /* The selection fallback below also works when the page is opened from file://. */
      }
      if (!copied) {
        const selection = window.getSelection();
        const range = document.createRange();
        range.selectNodeContents(template);
        selection.removeAllRanges();
        selection.addRange(range);
        try { copied = document.execCommand('copy'); } catch (_) {}
      }
      copyButton.textContent = copied ? '已复制 ✓' : '已选中，按 Ctrl / ⌘ + C 复制';
      clearTimeout(copyButton._resetTimer);
      copyButton._resetTimer = setTimeout(() => { copyButton.textContent = label; }, 1800);
    });
  }
})();

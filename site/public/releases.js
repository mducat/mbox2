// Shows the published GitHub releases, so that the site follows them without being edited.
// If GitHub does not answer, the page keeps its links to the releases page.
(() => {
  const REPO = 'mducat/mbox2';
  const API = 'https://api.github.com/repos/' + REPO + '/releases?per_page=10';
  const KEY = 'mbox2-releases';
  const FRESH = 10 * 60 * 1000; // GitHub allows each visitor 60 requests an hour
  const SHOWN = 4;
  const CHANGES = 6;

  const FRENCH = document.documentElement.lang === 'fr';
  const TEXT = FRENCH ? {
    version: (v) => 'Version ' + v,
    line: (v, date) => 'Version ' + v + ' du ' + date,
    facts: (date, size) => 'Publiée le ' + date + '. Windows 64 bits' + (size ? ', archive de ' + size + ' Mo' : '') + '.',
    more: (n) => (n === 1 ? 'et un autre changement' : 'et ' + n + ' autres changements'),
    notes: 'Lire les notes de cette version',
  } : {
    version: (v) => 'Version ' + v,
    line: (v, date) => 'Version ' + v + ', ' + date,
    facts: (date, size) => 'Released on ' + date + '. 64-bit Windows' + (size ? ', ' + size + ' MB archive' : '') + '.',
    more: (n) => (n === 1 ? 'and one more change' : 'and ' + n + ' more changes'),
    notes: 'Read the notes of this version',
  };

  const el = (tag, text, cls) => {
    const node = document.createElement(tag);
    if (text) node.textContent = text;
    if (cls) node.className = cls;
    return node;
  };
  const link = (text, href) => {
    const a = el('a', text);
    a.href = href;
    return a;
  };
  const isGitHub = (url) => typeof url === 'string' && url.startsWith('https://github.com/' + REPO + '/');

  function cached(maxAge) {
    try {
      const saved = JSON.parse(localStorage.getItem(KEY));
      return saved && Array.isArray(saved.releases) && Date.now() - saved.at < maxAge ? saved.releases : null;
    } catch { return null; }
  }

  async function load() {
    const recent = cached(FRESH);
    if (recent) return recent;
    try {
      const reply = await fetch(API, { headers: { Accept: 'application/vnd.github+json' } });
      if (!reply.ok) throw new Error('GitHub ' + reply.status);
      const releases = (await reply.json())
        .filter((r) => !r.draft && !r.prerelease && isGitHub(r.html_url))
        .map((r) => {
          const zip = r.assets.find((a) => /windows.*\.zip$/i.test(a.name) && isGitHub(a.browser_download_url));
          return { tag: r.tag_name, date: r.published_at, url: r.html_url, body: r.body || '', zip: zip && { url: zip.browser_download_url, size: zip.size } };
        });
      try { localStorage.setItem(KEY, JSON.stringify({ at: Date.now(), releases })); } catch { /* private browsing */ }
      return releases;
    } catch (error) {
      const old = cached(Infinity);
      if (old) return old;
      throw error;
    }
  }

  // The list items of the notes, without GitHub's « by @someone in <link> » and its list of contributors.
  function changes(body) {
    const items = [];
    let skip = false;
    for (const line of body.split(/\r?\n/)) {
      if (/^#/.test(line)) skip = /new contributors/i.test(line);
      const item = !skip && line.match(/^\s*[*-]\s+(.+)$/);
      if (item) {
        items.push(item[1]
          .replace(/\s+by @\S+ in https:\S+\s*$/, '')
          .replace(/\[([^\]]+)\]\([^)]+\)/g, '$1')
          .replace(/\*\*|`/g, '')
          .trim());
      }
    }
    return items;
  }

  const day = (iso) => new Date(iso).toLocaleDateString(FRENCH ? 'fr-FR' : 'en-GB', { day: 'numeric', month: 'long', year: 'numeric' });
  const version = (r) => r.tag.replace(/^v/, '');

  function entry(r) {
    const li = el('li', '', 'release');
    const title = el('div');
    title.append(el('h4', TEXT.version(version(r))));
    title.append(el('p', day(r.date)));
    const list = changes(r.body);
    const notes = el('div');
    if (list.length) {
      const ul = el('ul');
      list.slice(0, CHANGES).forEach((text) => ul.append(el('li', text)));
      const more = list.length - CHANGES;
      if (more > 0) {
        const last = el('li');
        last.append(link(TEXT.more(more), r.url));
        ul.append(last);
      }
      notes.append(ul);
    } else {
      notes.append(link(TEXT.notes, r.url));
    }
    li.append(title, notes);
    return li;
  }

  load().then((releases) => {
    if (!releases.length) return;
    const latest = releases[0];
    const all = (name) => document.querySelectorAll('[data-' + name + ']');
    if (latest.zip) all('download').forEach((a) => { a.href = latest.zip.url; });
    const size = latest.zip && Math.max(1, Math.round(latest.zip.size / 1e6));
    all('latest-title').forEach((h) => { h.textContent = TEXT.version(version(latest)); });
    all('latest-facts').forEach((p) => { p.textContent = TEXT.facts(day(latest.date), size); });
    all('version-line').forEach((p) => { p.textContent = TEXT.line(version(latest), day(latest.date)); p.hidden = false; });
    all('release-list').forEach((ol) => ol.replaceChildren(...releases.slice(0, SHOWN).map(entry)));
    all('releases').forEach((div) => { div.hidden = false; });
  }).catch((error) => console.warn('Releases:', error.message));
})();

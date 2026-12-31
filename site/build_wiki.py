#!/usr/bin/env python3
"""Writes the wiki of the site, in English and French, from its Markdown pages.

    pip install markdown==3.11.5
    python site/build_wiki.py                    site/wiki/*.md -> site/public/wiki/, site/wiki/fr/*.md -> site/public/fr/wiki/
    python site/build_wiki.py --translated NAME  says that the French page NAME.md is up to date with the English one, then the same
    python site/build_wiki.py --check            writes nothing, exit code 1 if a page is not up to date

The pages it writes are committed: the server only copies the repository. A page
links to another by its file, `chords.md#next-chord`, so links also work on GitHub.
A new page is a file in site/wiki/, its translation of the same name in
site/wiki/fr/, and its name in GROUPS below.

Each French page carries the fingerprint of the English page it was translated from
(`source`). When the English page changes, the script fails until the French one is
brought up to date and marked with --translated.
"""

import hashlib
import html
import re
import sys
from pathlib import Path

import markdown
from markdown.extensions.toc import TocExtension

SITE = Path(__file__).resolve().parent
PUBLIC = SITE / "public"
GITHUB = "https://github.com/mducat/mbox2"

# Title in each language, colour of the page headers (style.css), pages in reading order.
GROUPS = [
    ({"en": "Start", "fr": "Débuter"}, "blue", ["getting-started", "daw", "projects"]),
    ({"en": "Compose", "fr": "Composer"}, "yellow", ["composition", "chords", "melody", "rhythms", "library"]),
    ({"en": "Harmony and tunings", "fr": "Harmonie et tempéraments"}, "grey", ["harmony-maps", "scales", "tunings", "microtonal-midi", "timbre"]),
    ({"en": "Analyse and practise", "fr": "Analyser et pratiquer"}, "orange", ["analysis", "audio-analysis", "video", "practice"]),
    ({"en": "Files and code", "fr": "Fichiers et code"}, "blue", ["import-export", "development"]),
]
ORDER = [name for _, _, names in GROUPS for name in names]

LANGUAGES = {
    "en": {
        "source": "wiki", "url": "/wiki/", "home": "/", "download": "/#download",
        "wiki": "Wiki", "lead": "What each part of Music Box 2 does and how to use it.", "suffix": "Music Box 2 wiki",
        "Download": "Download", "licence": "Music Box 2, free software under the AGPLv3", "report": "Report a problem",
        "edit": "Edit this page", "edit_all": "Edit the wiki", "menu": "Wiki pages", "on_page": "On this page",
        "previous": "Previous", "next": "Next", "around": "Next pages",
        "other": "fr", "other_name": "Français",
    },
    "fr": {
        "source": "wiki/fr", "url": "/fr/wiki/", "home": "/fr/", "download": "/fr/#telecharger",
        "wiki": "Wiki", "lead": "Ce que fait chaque partie de Music Box 2, et comment s'en servir.", "suffix": "Wiki de Music Box 2",
        "Download": "Télécharger", "licence": "Music Box 2, logiciel libre sous licence AGPLv3", "report": "Signaler un problème",
        "edit": "Modifier cette page", "edit_all": "Modifier le wiki", "menu": "Pages du wiki", "on_page": "Sur cette page",
        "previous": "Précédent", "next": "Suivant", "around": "Pages suivantes",
        "other": "en", "other_name": "English",
    },
}

LAYOUT = """<!doctype html>
<html lang="{lang}">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{title} · {suffix}</title>
<meta name="description" content="{description}">
<meta name="theme-color" content="#15171c">
<link rel="canonical" href="https://musicbox2.com{url}">
<link rel="alternate" hreflang="en" href="https://musicbox2.com{url_en}">
<link rel="alternate" hreflang="fr" href="https://musicbox2.com{url_fr}">
<link rel="alternate" hreflang="x-default" href="https://musicbox2.com{url_en}">
<link rel="icon" href="/icon.svg" type="image/svg+xml">
<link rel="apple-touch-icon" href="/apple-touch-icon.png">
<link rel="preload" href="/fonts/gabarito-latin-wght-normal.woff2" as="font" type="font/woff2" crossorigin>
<link rel="stylesheet" href="/style.css">
<link rel="stylesheet" href="/wiki/wiki.css">
</head>
<body>

<header class="ink bar">
  <div class="wrap bar-in">
    <a class="brand" href="{home}"><img src="/icon.svg" alt="" width="44" height="44">Music Box 2</a>
    <nav aria-label="Site">
      <a href="{wiki_url}">Wiki</a>
      <a href="{download_url}">{download}</a>
      <a href="https://github.com/mducat/mbox2">GitHub</a>
      <a class="lang" href="{other_url}" hreflang="{other}" lang="{other}">{other_name}</a>
    </nav>
  </div>
</header>

<main>
<div class="{colour} wiki-head">
  <div class="wrap">
    <h1>{title}</h1>
    <p class="lead">{description}</p>
  </div>
</div>
{body}
</main>

<footer class="ink foot">
  <div class="wrap foot-in">
    <span>{licence}</span>
    <span class="foot-links"><a href="{edit}">{edit_text}</a><a href="https://github.com/mducat/mbox2/issues">{report}</a></span>
  </div>
</footer>
</body>
</html>
"""

errors = []


def esc(text):
    return html.escape(text, quote=True)


def spaced(page):
    """French spacing: no line break before : ; ? ! % » nor after «, code left alone."""
    parts = re.split(r"(<pre>.*?</pre>|<code>.*?</code>|<[^>]+>)", page, flags=re.S)
    for i in range(0, len(parts), 2):
        parts[i] = re.sub(r" ([:;?!%»])", "\u00a0\\1", parts[i]).replace("« ", "«\u00a0")
    return "".join(parts)


class Wiki:
    """The pages in one language."""

    def __init__(self, lang):
        self.lang, self.text = lang, LANGUAGES[lang]
        self.source = SITE / self.text["source"]
        self.output = PUBLIC / self.text["url"].strip("/")
        self.links = []
        for name in sorted({p.stem for p in self.source.glob("*.md")} ^ set(ORDER)):
            sys.exit(f"{name}: in site/{self.text['source']}/ or in GROUPS, but not in both")
        self.pages = {name: self.read(name) for name in ORDER}
        self.check_links()

    def read(self, name):
        """Front matter (title, description), HTML and list of sections of a page."""
        _, head, body = (self.source / f"{name}.md").read_text(encoding="utf-8").split("---\n", 2)
        meta = {}
        for line in head.splitlines():
            key, value = line.split(":", 1)
            meta[key] = value.strip().strip('"')

        md = markdown.Markdown(extensions=["tables", "fenced_code", TocExtension(toc_depth="2-3")], output_format="html")
        page = md.convert(body)

        def link(match):
            target, _, anchor = match[1].partition("#")
            target = target.removesuffix(".md")
            self.links.append((name, target, anchor))
            return f'href="{self.text["url"]}{target}/{"#" + anchor if anchor else ""}"'

        page = re.sub(r'href="([a-z0-9-]+\.md(?:#[^"]*)?)"', link, page)
        page = page.replace("<table>", '<div class="table"><table>').replace("</table>", "</table></div>")
        for src in re.findall(r'<img[^>]* src="([^"]+)"', page):
            if not (PUBLIC / src.lstrip("/")).is_file():
                errors.append(f"{self.lang}/{name}: no image {src}")
        sections = [(t["id"], t["name"]) for t in md.toc_tokens]
        return meta, page, sections

    def check_links(self):
        anchors = {name: set(re.findall(r' id="([^"]+)"', page)) for name, (_, page, _) in self.pages.items()}
        for source, target, anchor in self.links:
            if target not in self.pages:
                errors.append(f"{self.lang}/{source}: no page {target}.md")
            elif anchor and anchor not in anchors[target]:
                errors.append(f"{self.lang}/{source}: no section #{anchor} in {target}.md")

    def title(self, name):
        return esc(self.pages[name][0]["title"])

    def menu(self, current):
        lines = [f'<nav class="wiki-menu" aria-label="{self.text["menu"]}">']
        for title, _, names in GROUPS:
            lines.append(f"<h2>{title[self.lang]}</h2>\n<ul>")
            for name in names:
                here = ' aria-current="page"' if name == current else ""
                lines.append(f'<li><a href="{self.text["url"]}{name}/"{here}>{self.title(name)}</a></li>')
            lines.append("</ul>")
        return "\n".join(lines + ["</nav>"])

    def layout(self, title, description, path, colour, body, edit, edit_text):
        t, other = self.text, LANGUAGES[self.text["other"]]
        page = LAYOUT.format(
            lang=self.lang, title=esc(title), suffix=t["suffix"], description=esc(description), url=t["url"] + path,
            url_en=LANGUAGES["en"]["url"] + path, url_fr=LANGUAGES["fr"]["url"] + path, home=t["home"], wiki_url=t["url"],
            download_url=t["download"], download=t["Download"], other=t["other"], other_name=t["other_name"], other_url=other["url"] + path,
            colour=colour, body=body, edit=edit, edit_text=edit_text, licence=t["licence"], report=t["report"])
        return spaced(page) if self.lang == "fr" else page

    def files(self):
        """Path and content of every HTML page."""
        t, url, result = self.text, self.text["url"], {}
        for _, colour, names in GROUPS:
            for name in names:
                meta, page, sections = self.pages[name]
                toc = "".join(f'<li><a href="#{i}">{n}</a></li>' for i, n in sections)
                at = ORDER.index(name)
                around = []
                if at > 0:
                    around.append(f'<a href="{url}{ORDER[at - 1]}/"><span>{t["previous"]}</span>{self.title(ORDER[at - 1])}</a>')
                if at + 1 < len(ORDER):
                    around.append(f'<a class="next" href="{url}{ORDER[at + 1]}/"><span>{t["next"]}</span>{self.title(ORDER[at + 1])}</a>')
                body = (f'<div class="wiki-page"><div class="wrap wiki-in">\n{self.menu(name)}\n<article>\n'
                        f'<nav class="on-page" aria-label="{t["on_page"]}"><ul>{toc}</ul></nav>\n{page}\n'
                        f'<nav class="around" aria-label="{t["around"]}">{"".join(around)}</nav>\n</article>\n</div></div>')
                result[f"{name}/index.html"] = self.layout(meta["title"], meta["description"], f"{name}/", colour, body,
                                                           f"{GITHUB}/blob/main/site/{t['source']}/{name}.md", t["edit"])

        # The home page lists every section, so that the browser's own search finds a feature.
        blocks = []
        for title, _, names in GROUPS:
            cards = "\n".join(
                f'<div><h3><a href="{url}{name}/">{self.title(name)}</a></h3><p>{esc(self.pages[name][0]["description"])}</p>\n<ul>'
                + "".join(f'<li><a href="{url}{name}/#{i}">{n}</a></li>' for i, n in self.pages[name][2])
                + "</ul></div>"
                for name in names)
            blocks.append(f'<h2>{title[self.lang]}</h2>\n<div class="wiki-cards">\n{cards}\n</div>')
        result["index.html"] = self.layout(t["wiki"], t["lead"], "", "ink",
                                           '<div class="wiki-page"><div class="wrap wiki-home">\n' + "\n".join(blocks) + "\n</div></div>",
                                           f"{GITHUB}/tree/main/site/{t['source']}", t["edit_all"])
        return result


def fingerprint(name):
    return hashlib.sha256((SITE / "wiki" / f"{name}.md").read_text(encoding="utf-8").encode()).hexdigest()[:12]


def mark_translated(name):
    path = SITE / "wiki/fr" / f"{name}.md"
    _, head, body = path.read_text(encoding="utf-8").split("---\n", 2)
    lines = [line for line in head.splitlines() if not line.startswith("source:")]
    path.write_text("---\n" + "\n".join(lines + [f"source: {fingerprint(name)}"]) + "\n---\n" + body, encoding="utf-8", newline="\n")


args = sys.argv[1:]
if args and args[0] == "--translated":
    if len(args) < 2 or set(args[1:]) - set(ORDER):
        sys.exit("--translated: give the names of pages, such as chords")
    for name in args[1:]:
        mark_translated(name)
elif args not in ([], ["--check"]):
    sys.exit(__doc__)

wikis = [Wiki(lang) for lang in LANGUAGES]
for name in ORDER:
    if wikis[1].pages[name][0].get("source") != fingerprint(name):
        errors.append(f"fr/{name}: the English page has changed. Update site/wiki/fr/{name}.md, "
                      f"then run site/build_wiki.py --translated {name}")

count = 0
for wiki in wikis:
    files = wiki.files()
    count += len(files)
    written = {p.relative_to(wiki.output).as_posix() for p in wiki.output.rglob("*.html")}
    where = f"site/public{wiki.text['url']}"
    if args == ["--check"]:
        for path in sorted(written ^ set(files)):
            errors.append(f"{where}{path}: missing or left over, run site/build_wiki.py")
        for path in sorted(written & set(files)):
            if (wiki.output / path).read_text(encoding="utf-8") != files[path]:
                errors.append(f"{where}{path}: not up to date, run site/build_wiki.py")
    else:
        for path in written - set(files):
            (wiki.output / path).unlink()
        for path, text in files.items():
            (wiki.output / path).parent.mkdir(parents=True, exist_ok=True)
            (wiki.output / path).write_text(text, encoding="utf-8", newline="\n")

for error in errors:
    print(error)
if errors:
    sys.exit(1)
print(f"{count} pages, {sum(len(wiki.links) for wiki in wikis)} links between them")

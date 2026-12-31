#!/usr/bin/env python3
"""Writes the wiki of the site from its Markdown pages.

    pip install markdown==3.11.5
    python site/build_wiki.py            site/wiki/*.md -> site/public/wiki/, exit code 1 on a broken link
    python site/build_wiki.py --check    writes nothing, exit code 1 if a page is not up to date

The pages it writes are committed: the server only copies the repository. A page
links to another by its file, `chords.md#next-chord`, so links also work on GitHub.
A new page is a file in site/wiki/ and its name in GROUPS below.
"""

import html
import re
import sys
from pathlib import Path

import markdown
from markdown.extensions.toc import TocExtension

SITE = Path(__file__).resolve().parent
SOURCE = SITE / "wiki"
PUBLIC = SITE / "public"
OUTPUT = PUBLIC / "wiki"

# Title, colour of the page headers (style.css), pages in reading order.
GROUPS = [
    ("Start", "blue", ["getting-started", "daw", "projects"]),
    ("Compose", "yellow", ["composition", "chords", "melody", "rhythms", "library"]),
    ("Harmony and tunings", "grey", ["harmony-maps", "scales", "tunings", "microtonal-midi", "timbre"]),
    ("Analyse and practise", "orange", ["analysis", "audio-analysis", "video", "practice"]),
    ("Files and code", "blue", ["import-export", "development"]),
]

LAYOUT = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{title} · Music Box 2 wiki</title>
<meta name="description" content="{description}">
<meta name="theme-color" content="#15171c">
<link rel="canonical" href="https://musicbox2.com{url}">
<link rel="icon" href="/icon.svg" type="image/svg+xml">
<link rel="apple-touch-icon" href="/apple-touch-icon.png">
<link rel="preload" href="/fonts/gabarito-latin-wght-normal.woff2" as="font" type="font/woff2" crossorigin>
<link rel="stylesheet" href="/style.css">
<link rel="stylesheet" href="/wiki/wiki.css">
</head>
<body>

<header class="ink bar">
  <div class="wrap bar-in">
    <a class="brand" href="/"><img src="/icon.svg" alt="" width="44" height="44">Music Box 2</a>
    <nav aria-label="Site">
      <a href="/wiki/">Wiki</a>
      <a href="/#download">Download</a>
      <a href="https://github.com/mducat/mbox2">GitHub</a>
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
    <span>Music Box 2, free software under the AGPLv3</span>
    <span class="foot-links"><a href="{edit}">{edit_text}</a><a href="https://github.com/mducat/mbox2/issues">Report a problem</a></span>
  </div>
</footer>
</body>
</html>
"""

errors = []


def read(name):
    """Front matter (title, description) and Markdown text of a page."""
    text = (SOURCE / f"{name}.md").read_text(encoding="utf-8")
    _, head, body = text.split("---\n", 2)
    meta = {}
    for line in head.splitlines():
        key, value = line.split(":", 1)
        meta[key] = value.strip().strip('"')
    return meta, body


def sections(tokens):
    return [(t["id"], t["name"]) for t in tokens]


def convert(name, body):
    md = markdown.Markdown(extensions=["tables", "fenced_code", TocExtension(toc_depth="2-3")], output_format="html")
    page = md.convert(body)

    def link(match):
        target, _, anchor = match[1].partition("#")
        links.append((name, target.removesuffix(".md") or name, anchor))
        return f'href="/wiki/{target.removesuffix(".md")}/{"#" + anchor if anchor else ""}"'

    page = re.sub(r'href="([a-z0-9-]+\.md(?:#[^"]*)?)"', link, page)
    page = page.replace("<table>", '<div class="table"><table>').replace("</table>", "</table></div>")
    for src in re.findall(r'<img[^>]* src="([^"]+)"', page):
        if not (PUBLIC / src.lstrip("/")).is_file():
            errors.append(f"{name}: no image {src}")
    return page, md.toc_tokens


def side_menu(current):
    lines = ['<nav class="wiki-menu" aria-label="Wiki pages">']
    for title, _, names in GROUPS:
        lines.append(f"<h2>{title}</h2>\n<ul>")
        for name in names:
            here = ' aria-current="page"' if name == current else ""
            lines.append(f'<li><a href="/wiki/{name}/"{here}>{esc(pages[name][0]["title"])}</a></li>')
        lines.append("</ul>")
    return "\n".join(lines + ["</nav>"])


def esc(text):
    return html.escape(text, quote=True)


def layout(title, description, url, colour, body, edit, edit_text):
    return LAYOUT.format(title=esc(title), description=esc(description), url=url, colour=colour, body=body, edit=edit, edit_text=edit_text)


links = []
order = [name for _, _, names in GROUPS for name in names]
found = {p.stem for p in SOURCE.glob("*.md")}
for name in sorted(found ^ set(order)):
    sys.exit(f"{name}: in site/wiki/ or in GROUPS, but not in both")

pages = {}
for name in order:
    meta, body = read(name)
    pages[name] = (meta, *convert(name, body))

anchors = {name: set(re.findall(r' id="([^"]+)"', page)) for name, (_, page, _) in pages.items()}
for source, target, anchor in links:
    if target not in pages:
        errors.append(f"{source}: no page {target}.md")
    elif anchor and anchor not in anchors[target]:
        errors.append(f"{source}: no section #{anchor} in {target}.md")

files = {}
GITHUB = "https://github.com/mducat/mbox2"
for title, colour, names in GROUPS:
    for name in names:
        meta, page, tokens = pages[name]
        toc = "".join(f'<li><a href="#{i}">{n}</a></li>' for i, n in sections(tokens))
        at = order.index(name)
        around = []
        if at > 0:
            around.append(f'<a href="/wiki/{order[at - 1]}/"><span>Previous</span>{esc(pages[order[at - 1]][0]["title"])}</a>')
        if at + 1 < len(order):
            around.append(f'<a class="next" href="/wiki/{order[at + 1]}/"><span>Next</span>{esc(pages[order[at + 1]][0]["title"])}</a>')
        body = (f'<div class="wiki-page"><div class="wrap wiki-in">\n{side_menu(name)}\n<article>\n'
                f'<nav class="on-page" aria-label="On this page"><ul>{toc}</ul></nav>\n{page}\n'
                f'<nav class="around" aria-label="Next pages">{"".join(around)}</nav>\n</article>\n</div></div>')
        files[f"{name}/index.html"] = layout(meta["title"], meta["description"], f"/wiki/{name}/", colour, body,
                                             f"{GITHUB}/blob/main/site/wiki/{name}.md", "Edit this page")

# The home page lists every section, so that the browser's own search finds a feature.
blocks = []
for title, _, names in GROUPS:
    cards = "\n".join(
        f'<div><h3><a href="/wiki/{name}/">{esc(pages[name][0]["title"])}</a></h3><p>{esc(pages[name][0]["description"])}</p>\n<ul>'
        + "".join(f'<li><a href="/wiki/{name}/#{i}">{n}</a></li>' for i, n in sections(pages[name][2]))
        + "</ul></div>"
        for name in names)
    blocks.append(f'<h2>{title}</h2>\n<div class="wiki-cards">\n{cards}\n</div>')
files["index.html"] = layout("Wiki", "What each part of Music Box 2 does and how to use it.", "/wiki/", "ink",
                             '<div class="wiki-page"><div class="wrap wiki-home">\n' + "\n".join(blocks) + "\n</div></div>",
                             f"{GITHUB}/tree/main/site/wiki", "Edit the wiki")

written = {str(p.relative_to(OUTPUT)).replace("\\", "/") for p in OUTPUT.rglob("*.html")}
if "--check" in sys.argv:
    for path in sorted(written ^ set(files)):
        errors.append(f"site/public/wiki/{path}: missing or left over, run site/build_wiki.py")
    for path in sorted(written & set(files)):
        if (OUTPUT / path).read_text(encoding="utf-8") != files[path]:
            errors.append(f"site/public/wiki/{path}: not up to date, run site/build_wiki.py")
else:
    for path in written - set(files):
        (OUTPUT / path).unlink()
    for path, text in files.items():
        (OUTPUT / path).parent.mkdir(parents=True, exist_ok=True)
        (OUTPUT / path).write_text(text, encoding="utf-8", newline="\n")

for error in errors:
    print(error)
if errors:
    sys.exit(1)
print(f"{len(files)} pages, {len(links)} links between them")

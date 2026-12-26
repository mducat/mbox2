#!/usr/bin/env python3
"""Checks the translation catalogues against the sources.

    python3 tools/check_translations.py            lists the problems, exit code 1 if there are any
    python3 tools/check_translations.py --list de  prints the catalogue of a language, to read it over

Problems: a text given to tr(), trf() or loc() that a catalogue misses, a catalogue
line whose French text no longer exists in the sources, a translation that lost or
gained a {0}, a plural {0|one|few|many} without its forms or whose number the call
does not give, an empty or doubled line. How to add a text: Translation.h.
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCES = ["core/src", "core/include", "video/src", "video/include", "plugin/Source"]
CATALOGUES = ROOT / "core/src/i18n"
LANGUAGES = ["en", "de", "es", "it", "pt", "pl"]

TOKEN = re.compile(
    r"""(?P<comment>//[^\n]*|/\*.*?\*/)
      | (?P<raw>R"(?P<tag>[^(\s]*)\((?P<rawtext>.*?)\)(?P=tag)")
      | (?P<string>"(?:[^"\\\n]|\\.)*")
      | (?P<char>(?<![0-9A-Za-z_])'(?:[^'\\\n]|\\.)+')
      | (?P<word>[A-Za-z_]\w*)
      | (?P<other>\S)""",
    re.S | re.X,
)
ESCAPE = re.compile(rb"\\(?:x([0-9A-Fa-f]+)|u([0-9A-Fa-f]{4})|([0-7]{1,3})|(.))", re.S)


def decode(literal):
    """The text of a C++ string literal, quotes included."""

    def one(m):
        if m[1]:
            return bytes([int(m[1], 16) & 255])
        if m[2]:
            return chr(int(m[2], 16)).encode()
        if m[3]:
            return bytes([int(m[3], 8) & 255])
        return {b"n": b"\n", b"t": b"\t"}.get(m[4], m[4])

    return ESCAPE.sub(one, literal[1:-1].encode()).decode("utf-8", "replace")


def tokens(path):
    """(kind, text, line), with adjacent string literals joined."""
    source = path.read_text(encoding="utf-8")
    out, line, at = [], 1, 0
    for m in TOKEN.finditer(source):
        line += source.count("\n", at, m.start())
        at = m.start()
        if m["comment"]:
            continue
        if m["raw"] or m["string"]:
            text = m["rawtext"] if m["raw"] else decode(m["string"])
            if out and out[-1][0] == "string":
                out[-1] = ("string", out[-1][1] + text, out[-1][2])
            else:
                out.append(("string", text, line))
        else:
            out.append(("word" if m["word"] else "other", m[0], line))
    return out


def translated_texts(toks):
    """(text, line, number of values given) for the literals of the first argument of each tr(), trf(), loc():
    both sides of a ?:, not nested calls."""
    for i, (kind, text, _) in enumerate(toks):
        if kind != "word" or text not in ("tr", "trf", "loc") or i + 1 >= len(toks) or toks[i + 1][1] != "(":
            continue
        depth = values = 0
        found = []
        for j in range(i + 1, len(toks)):
            k, t, line = toks[j]
            if k == "string":
                if depth == 1 and not values:
                    found.append((j, t, line))
            elif t in "([{" and k == "other":
                depth += 1
            elif t in ")]}" and k == "other":
                depth -= 1
                if depth == 0:
                    break
            elif t == "," and depth == 1:
                values += 1
            elif values:
                continue
            elif t == "?" and depth == 1:
                found = [f for f in found if f[0] > j]
        for _, t, line in found:
            yield t, line, values


def catalogue(language):
    toks = [t for t in tokens(CATALOGUES / f"{language}.cpp")]
    strings = [(t, line) for kind, t, line in toks if kind == "string"][1:]  # after the #include
    return list(zip(strings[0::2], strings[1::2]))


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    if len(sys.argv) == 3 and sys.argv[1] == "--list":
        for (french, _), (translation, _) in catalogue(sys.argv[2]):
            print(f"{french!r}\n    {translation!r}")
        return 0

    used, values, literals = {}, {}, set()
    for folder in SOURCES:
        for path in sorted((ROOT / folder).rglob("*")):
            if path.suffix not in (".cpp", ".h") or CATALOGUES in path.parents:
                continue
            toks = tokens(path)
            literals.update(t for kind, t, _ in toks if kind == "string")
            for text, line, given in translated_texts(toks):
                if text:
                    values[text] = min((given, f"{path.relative_to(ROOT)}:{line}"), values.get(text, (99, "")))
                    used.setdefault(text, f"{path.relative_to(ROOT).as_posix()}:{line}")

    problems = []
    for language in ["fr"] + LANGUAGES:
        seen = set()
        for (french, line), (translation, _) in catalogue(language):
            where = f"core/src/i18n/{language}.cpp:{line}"
            if french in seen:
                problems.append(f"{where}: twice: {french!r}")
            seen.add(french)
            if not translation:
                problems.append(f"{where}: empty: {french!r}")
            if french not in literals:
                problems.append(f"{where}: no longer in the sources: {french!r}")
            if set(re.findall(r"\{\d+\}", french)) != set(re.findall(r"\{\d+\}", translation)):
                problems.append(f"{where}: not the same {{0}}, {{1}}...: {french!r}")
            for index, forms in re.findall(r"\{(\d+)\|([^}]*)\}", translation):
                if forms.count("|") not in (2, 3):
                    problems.append(f"{where}: a plural has 3 or 4 forms: {translation!r}")
                given, call = values.get(french, (99, ""))
                if int(index) >= given:
                    problems.append(f"{call}: give the number to loc() or trf() for the plural of {language}: {french!r}")
        for text, where in used.items():
            if text not in seen and (language != "fr" or "@@" in text):
                problems.append(f"{where}: missing in {language}.cpp: {text!r}")

    print("\n".join(problems) or f"{len(used)} texts, all translated in {', '.join(LANGUAGES)}")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())

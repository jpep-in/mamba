# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""Checks the documentation: links and anchors, French/English parity, notes.

Usage:
  python3 -I scripts/check-docs.py              whole documentation
  python3 -I scripts/check-docs.py FILE...      the given files and their translations
  python3 -I scripts/check-docs.py --changed    files changed since HEAD; also reports a
                                                page changed in one language only

Rules checked:
- every local link resolves, and every #anchor exists in its target;
- docs/fr and docs/en hold the same files; each page links to its translation on
  its third line, has the same number of headings, code blocks and table rows as
  its translation, and links to the same local files;
- a note is named xx-nn-subject.md, ends with a revisions section, appears in the
  notes index and is cited by at least one other page.
Exit code 0 when clean, 1 when problems are found.
"""
import os
import re
import subprocess
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
LANGS = ("fr", "en")
OTHER = {"fr": "en", "en": "fr"}
REVISIONS = {"fr": "## Révisions", "en": "## Revisions"}
NOTE_NAME = re.compile(r"^[a-z]{2}-\d{2}-[a-z0-9-]+\.md$")
LINK = re.compile(r"\]\(([^)\s]+)\)")
EXTRA = ["README.md", "README.fr.md", "AGENTS.md"]


def rel(path):
    return os.path.relpath(path, ROOT)


def slug(heading):
    heading = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", heading).replace("`", "")
    return re.sub(r"[^\w\- ]", "", heading.strip().lower(), flags=re.U).replace(" ", "-")


def outline(path):
    """Headings, anchors, code blocks, table rows and local link targets of a page."""
    headings, anchors, rows, blocks, links = [], set(), 0, 0, []
    inside = False
    for line in open(path, encoding="utf-8"):
        if line.startswith("```"):
            inside = not inside
            blocks += inside
            continue
        if inside:
            continue
        m = re.match(r"(#{1,6}) (.*)", line)
        if m:
            headings.append(len(m.group(1)))
            anchors.add(slug(m.group(2)))
        if line.startswith("|") and not re.match(r"^\|[\s:|-]+\|\s*$", line):
            rows += 1
        links += LINK.findall(re.sub(r"`[^`]*`", "", line))  # not inside code spans
    return {"headings": headings, "anchors": anchors, "rows": rows, "blocks": blocks, "links": links}


_cache = {}


def page(path):
    if path not in _cache:
        _cache[path] = outline(path)
    return _cache[path]


def all_pages():
    pages = [os.path.join(ROOT, f) for f in EXTRA]
    for lang in LANGS:
        for base, _, files in os.walk(os.path.join(ROOT, "docs", lang)):
            pages += [os.path.join(base, f) for f in files if f.endswith(".md")]
    for base, dirs, files in os.walk(os.path.join(ROOT, ".claude")):
        if base == os.path.join(ROOT, ".claude") and "worktrees" in dirs:
            dirs.remove("worktrees")                        # other checkouts, checked there
        pages += [os.path.join(base, f) for f in files if f.endswith(".md")]
    return sorted(p for p in pages if os.path.exists(p))


def language_of(path):
    parts = rel(path).split(os.sep)
    return parts[1] if len(parts) > 2 and parts[0] == "docs" and parts[1] in LANGS else None


def counterpart(path):
    lang = language_of(path)
    if lang is None:
        return None
    return os.path.join(ROOT, "docs", OTHER[lang], *rel(path).split(os.sep)[2:])


def check_links(path, problems):
    for target in page(path)["links"]:
        if target.startswith(("http://", "https://", "mailto:")):
            continue
        file, _, anchor = target.partition("#")
        resolved = os.path.normpath(os.path.join(os.path.dirname(path), file)) if file else path
        if not os.path.exists(resolved):
            problems.append(f"{rel(path)}: broken link {target}")
        elif anchor and resolved.endswith(".md") and anchor not in page(resolved)["anchors"]:
            problems.append(f"{rel(path)}: missing anchor {target}")


def local_targets(path):
    out = set()
    for target in page(path)["links"]:
        file = target.partition("#")[0]
        if file and not file.startswith(("http://", "https://", "mailto:")):
            resolved = os.path.normpath(os.path.join(os.path.dirname(path), file))
            if language_of(resolved):
                resolved = os.path.join("docs", "*", *rel(resolved).split(os.sep)[2:])
            name = rel(resolved) if os.path.isabs(resolved) else resolved
            # A README pair outside docs/ (the root one, src/clarice): README.md
            # and README.fr.md count as the same target.
            if os.path.basename(name) == "README.fr.md":
                name = os.path.join(os.path.dirname(name), "README.md")
            out.add(name)
    return out


def check_pair(path, problems):
    other = counterpart(path)
    if other is None:
        return
    if not os.path.exists(other):
        problems.append(f"{rel(path)}: no translation at {rel(other)}")
        return
    lines = open(path, encoding="utf-8").read().split("\n")
    expected = os.path.relpath(other, os.path.dirname(path))
    if len(lines) < 3 or f"({expected})" not in lines[2]:
        problems.append(f"{rel(path)}: third line must link to its translation ({expected})")
    a, b = page(path), page(other)
    for key in ("headings", "blocks", "rows"):
        if a[key] != b[key]:
            problems.append(f"{rel(path)}: {key} differ from {rel(other)}")
    mine, theirs = local_targets(path) - {"docs/*/" + rel(path).split(os.sep, 2)[2]}, local_targets(other)
    theirs -= {"docs/*/" + rel(other).split(os.sep, 2)[2]}
    if mine != theirs:
        problems.append(f"{rel(path)}: links differ from {rel(other)}: "
                        f"{sorted(mine ^ theirs)}")


def check_note(path, problems, citations):
    lang = language_of(path)
    name = os.path.basename(path)
    if lang is None or rel(path).split(os.sep)[2] != "notes" or name == "README.md":
        return
    if not NOTE_NAME.match(name):
        problems.append(f"{rel(path)}: note name must be xx-nn-subject.md")
    if REVISIONS[lang] not in open(path, encoding="utf-8").read():
        problems.append(f"{rel(path)}: missing '{REVISIONS[lang]}' section")
    index = os.path.join(ROOT, "docs", lang, "notes", "README.md")
    if os.path.exists(index) and f"({name})" not in open(index, encoding="utf-8").read():
        problems.append(f"{rel(path)}: not listed in {rel(index)}")
    if os.path.normpath(path) not in citations:
        problems.append(f"{rel(path)}: cited by no page outside the notes")


def citations_outside_notes():
    cited = set()
    for p in all_pages():
        if os.sep + "notes" + os.sep in p:
            continue
        for target in page(p)["links"]:
            file = target.partition("#")[0]
            if file:
                cited.add(os.path.normpath(os.path.join(os.path.dirname(p), file)))
    return cited


def check_tree(problems):
    trees = {}
    for lang in LANGS:
        base = os.path.join(ROOT, "docs", lang)
        trees[lang] = {os.path.relpath(os.path.join(b, f), base)
                       for b, _, fs in os.walk(base) for f in fs if f.endswith(".md")}
    for lang in LANGS:
        for missing in sorted(trees[OTHER[lang]] - trees[lang]):
            problems.append(f"docs/{lang}/{missing}: missing (exists in docs/{OTHER[lang]})")


def changed_files():
    out = subprocess.run(["git", "status", "--porcelain"], cwd=ROOT, capture_output=True,
                         text=True).stdout
    files = []
    for line in out.splitlines():
        path = line[3:].split(" -> ")[-1].strip('"')
        if path.endswith(".md"):
            files.append(os.path.join(ROOT, path))
    return files


def main(argv):
    problems = []
    citations = citations_outside_notes()
    changed = "--changed" in argv
    args = [a for a in argv if a != "--changed"]
    if changed:
        files = changed_files()
        names = {os.path.normpath(f) for f in files}
        for f in files:
            other = counterpart(f)
            if other and os.path.exists(f) and os.path.normpath(other) not in names:
                problems.append(f"{rel(f)}: changed without its translation {rel(other)}")
        targets = [f for f in files if os.path.exists(f)]
    elif args:
        targets = [os.path.abspath(a) for a in args]
    else:
        targets = all_pages()
        check_tree(problems)
    seen = set()
    for path in targets:
        if not path.endswith(".md") or not os.path.exists(path):
            continue
        for p in (path, counterpart(path)):
            if p and os.path.exists(p) and p not in seen:
                seen.add(p)
                check_links(p, problems)
                check_note(p, problems, citations)
        check_pair(path, problems)
    for p in dict.fromkeys(problems):
        print(p)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

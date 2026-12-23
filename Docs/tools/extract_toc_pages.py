# -*- coding: utf-8 -*-
"""Find the PDF page of each chapter heading and write a JSON page map."""
import json
import re
from pathlib import Path

from pypdf import PdfReader

ROOT = Path(__file__).resolve().parent
DOCS = ROOT.parent
BASE = "四人联机ARPG_需求方案_v0.4"
body = (ROOT / "requirements_body_v04.md").read_text(encoding="utf-8")
chapters = [
    line[3:].strip()
    for line in body.splitlines()
    if line.startswith("## ") and not line.startswith("### ")
]


def norm(text: str) -> str:
    return re.sub(r"\s+", "", text)


reader = PdfReader(str(DOCS / f"{BASE}.pdf"))
pages = [norm(page.extract_text() or "") for page in reader.pages]
mapping = {}
missing = []
for title in chapters:
    needle = norm(title)
    found = None
    for idx, text in enumerate(pages, start=1):
        if needle in text:
            # chapter headings start new pages; prefer the last occurrence so
            # the TOC page (page 2) is not counted as the chapter itself
            found = idx
    if found is None:
        missing.append(title)
    else:
        mapping[title] = str(found)

(ROOT / "toc_pages.json").write_text(
    json.dumps(mapping, ensure_ascii=False, indent=2), encoding="utf-8"
)
print(f"pages: {len(pages)}")
for title in chapters:
    print(f"{mapping.get(title, '??'):>4}  {title}")
if missing:
    print("MISSING:", " | ".join(missing))

# -*- coding: utf-8 -*-
"""Sanity-check the generated requirement document and PDF."""
import json
import zipfile
from pathlib import Path

from docx import Document
from docx.table import Table
from docx.text.paragraph import Paragraph
from pypdf import PdfReader

DOCS = Path(__file__).resolve().parent.parent
BASE = "四人联机ARPG_需求方案_v0.4"
docx_path = DOCS / f"{BASE}.docx"
pdf_path = DOCS / f"{BASE}.pdf"
md_path = DOCS / f"{BASE}.md"
toc_map = json.loads((DOCS / "tools" / "toc_pages.json").read_text(encoding="utf-8"))

with zipfile.ZipFile(docx_path) as zf:
    assert zf.testzip() is None, "DOCX zip CRC failure"

doc = Document(str(docx_path))
all_parts = [p.text for p in doc.paragraphs]
for table in doc.tables:
    for row in table.rows:
        for cell in row.cells:
            all_parts.append(cell.text)
text = "\n".join(all_parts)

for marker in ("**", "```", "|---"):
    assert marker not in text, f"Markdown marker leaked: {marker}"

for prefix, count in (("FR", 56), ("NFR", 14), ("AC", 10), ("R", 8), ("D", 16)):
    missing = []
    for num in range(1, count + 1):
        ident = f"{prefix}-{num:02d}" if prefix in ("NFR", "AC") else f"{prefix}-{num:02d}"
        if ident not in text:
            missing.append(ident)
    assert not missing, f"Missing IDs: {missing}"

toc_titles = [p.text.split("\t")[0] for p in doc.paragraphs if p.style.name == "TOC Item"]
assert toc_titles == list(toc_map.keys()), "TOC titles differ from page map"
for p in doc.paragraphs:
    if p.style.name == "TOC Item":
        title, page = p.text.split("\t")
        assert page == toc_map[title], f"TOC page mismatch for {title}: {page} != {toc_map[title]}"

h1 = [p for p in doc.paragraphs if p.style.name == "Heading 1"]
h2 = [p for p in doc.paragraphs if p.style.name == "Heading 2"]
assert len(h1) == 12, f"Unexpected chapter count: {len(h1)}"

reader = PdfReader(str(pdf_path))
assert len(reader.pages) == 37, f"Unexpected PDF page count: {len(reader.pages)}"
assert "9. 已确认基线与默认处理" in text, "Baseline chapter title missing"
assert "D-16" in text and "v0.4" in text, "v0.4 baseline markers missing"

print("OK")
print(f"PDF pages: {len(reader.pages)}")
print(f"Word paragraphs: {len(doc.paragraphs)}, tables: {len(doc.tables)}, H1: {len(h1)}, H2: {len(h2)}")
print(f"Word bytes: {docx_path.stat().st_size}, PDF bytes: {pdf_path.stat().st_size}, MD bytes: {md_path.stat().st_size}")
print("IDs: FR 56, NFR 14, AC 10, R 8, D 16; TOC page map matches.")

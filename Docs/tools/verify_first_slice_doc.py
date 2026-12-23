# -*- coding: utf-8 -*-
"""Sanity-check the S1 v0.2 (Q1-B) content/UI spec and its image."""
import zipfile
from pathlib import Path

from docx import Document
from pypdf import PdfReader

DOCS = Path(__file__).resolve().parent.parent
BASE = "首个战斗切片_内容与界面规格_v0.2"
VERSION = "v0.2"
docx_path = DOCS / f"{BASE}.docx"
pdf_path = DOCS / f"{BASE}.pdf"
md_path = DOCS / f"{BASE}.md"
image_path = DOCS / "assets" / "hud_s1_v02_wireframe.png"
legacy_md = DOCS / "首个战斗切片_内容与界面规格_v0.1.md"

for path in (docx_path, pdf_path, md_path, image_path, legacy_md):
    assert path.exists(), f"Missing deliverable: {path}"

with zipfile.ZipFile(docx_path) as zf:
    assert zf.testzip() is None, "DOCX zip CRC failure"

doc = Document(str(docx_path))
parts = [p.text for p in doc.paragraphs]
for table in doc.tables:
    for row in table.rows:
        for cell in row.cells:
            parts.append(cell.text)
text = "\n".join(parts)

for marker in ("**", "```", "|---", "`"):
    assert marker not in text, f"Markdown marker leaked: {marker}"

for num in range(1, 15):
    ident = f"S1-{num:02d}"
    assert ident in text, f"Missing acceptance item: {ident}"

for phrase in (
    "训练假人",
    "闪避只做无敌帧，不做位移",
    "F1 日志、F2 伤害数字、F3 无敌帧",
    "首个可运行战斗切片",
    "Q1-B",
    "Listen Server",
    "服务器权威",
    "2–4 人",
    "LMB、Q、Shift",
):
    assert phrase in text, f"Missing expected phrase: {phrase}"

assert len(doc.inline_shapes) == 1, "Expected exactly one HUD wireframe image"
h1 = [p for p in doc.paragraphs if p.style.name == "Heading 1"]
assert len(h1) == 6, f"Unexpected section count: {len(h1)}"

md_text = md_path.read_text(encoding="utf-8")
assert VERSION in md_text, "Missing version in markdown"
assert "v0.2（Q1-B 范围已确认）" in md_text, "Missing version label in markdown"
assert "assets/hud_s1_v02_wireframe.png" in md_text, "Markdown must reference the v0.2 wireframe"

reader = PdfReader(str(pdf_path))
assert len(reader.pages) >= 8, f"Unexpected PDF page count: {len(reader.pages)}"

print("OK")
print(f"PDF pages: {len(reader.pages)}")
print(f"Word paragraphs: {len(doc.paragraphs)}, tables: {len(doc.tables)}, H1: {len(h1)}, images: {len(doc.inline_shapes)}")
print(f"Word bytes: {docx_path.stat().st_size}, PDF bytes: {pdf_path.stat().st_size}, MD bytes: {md_path.stat().st_size}")
print("S1-01..S1-14 present; Q1-B defaults and v0.2 wireframe image present; v0.1 preserved.")

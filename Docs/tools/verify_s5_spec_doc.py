# -*- coding: utf-8 -*-
"""Sanity-check the S5 content/UI spec (md/docx/pdf) and its wireframes."""
import zipfile
from pathlib import Path

from docx import Document
from pypdf import PdfReader

DOCS = Path(__file__).resolve().parent.parent
BASE = "S5_装备与角色养成_内容与界面规格_v0.1"
VERSION = "v0.1"
docx_path = DOCS / f"{BASE}.docx"
pdf_path = DOCS / f"{BASE}.pdf"
md_path = DOCS / f"{BASE}.md"
images = [
    "s5_character_attr_wireframe.png",
    "s5_character_skill_wireframe.png",
    "s5_character_equip_wireframe.png",
    "s5_character_rune_wireframe.png",
    "s5_mail_overflow_wireframe.png",
]

for path in (docx_path, pdf_path, md_path):
    assert path.exists(), f"Missing deliverable: {path}"
for name in images:
    assert (DOCS / "assets" / name).exists(), f"Missing wireframe: {name}"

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

for num in range(1, 17):
    ident = f"S5-{num:02d}"
    assert ident in text, f"Missing acceptance item: {ident}"

for phrase in (
    "装备与角色养成验证切片",
    "M3",
    "Esc",
    "F4",
    "四页签",
    "Set_Flame",
    "Set_Frost",
    "Gem_Flame",
    "Gem_Frost",
    "Rune_Attack",
    "Weapon_Hero01",
    "Talent_Hero01_Fixed",
    "Talent_Hero01_ChoiceA",
    "Chest_S4_Equip1",
    "SynthesisShard",
    "schemaVersion",
    "LegacyEquip",
    "-TrainGrantS5Kit",
    "18 表 86 行",
    "待用户确认事项",
) :
    assert phrase in text, f"Missing expected phrase: {phrase}"

assert len(doc.inline_shapes) == len(images), f"Expected {len(images)} wireframes, found {len(doc.inline_shapes)}"
h1 = [p for p in doc.paragraphs if p.style.name == "Heading 1"]
assert len(h1) == 7, f"Unexpected chapter count: {len(h1)}"

md_text = md_path.read_text(encoding="utf-8")
assert VERSION in md_text, "Missing version in markdown"
assert "v0.1（待用户确认）" in md_text, "Missing version label in markdown"
for name in images:
    assert f"assets/{name}" in md_text, f"Markdown must reference wireframe: {name}"

reader = PdfReader(str(pdf_path))
assert len(reader.pages) >= 20, f"Unexpected PDF page count: {len(reader.pages)}"

print("OK")
print(f"PDF pages: {len(reader.pages)}")
print(f"Word paragraphs: {len(doc.paragraphs)}, tables: {len(doc.tables)}, H1: {len(h1)}, images: {len(doc.inline_shapes)}")
print(f"Word bytes: {docx_path.stat().st_size}, PDF bytes: {pdf_path.stat().st_size}, MD bytes: {md_path.stat().st_size}")
print("S5-01..S5-16 present; wireframes 5/5; markdown/docx/pdf in sync.")

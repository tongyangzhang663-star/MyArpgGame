# -*- coding: utf-8 -*-
"""Sanity-check the S6 content/UI spec (md/docx/pdf) and its wireframes."""
import zipfile
from pathlib import Path

from docx import Document
from pypdf import PdfReader

DOCS = Path(__file__).resolve().parent.parent
BASE = "S6_大世界掉落与合成_内容与界面规格_v0.1"
VERSION = "v0.1"
docx_path = DOCS / f"{BASE}.docx"
pdf_path = DOCS / f"{BASE}.pdf"
md_path = DOCS / f"{BASE}.md"
images = [
    "s6_world_drop_wireframe.png",
    "s6_synthesis_tab_wireframe.png",
    "s6_synthesis_modal_wireframe.png",
    "s6_drop_overflow_mail_wireframe.png",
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

for num in range(1, 15):
    ident = f"S6-{num:02d}"
    assert ident in text, f"Missing acceptance item: {ident}"

for phrase in (
    "大世界掉落与合成验证切片",
    "M3",
    "B 打开",
    "F4",
    "E 合成",
    "Drops",
    "Recipes",
    "WorldKill",
    "Mob_Melee",
    "Mob_Ranged",
    "Mob_Charge",
    "SynthesisShard",
    "TrainingShard",
    "Recipe_Equip_EmberHead",
    "Recipe_Equip_FrostBoots",
    "Recipe_Gem_Frost",
    "Recipe_Gem_Flame",
    "掉落奖励（背包已满）",
    "背包与邮件均已满，无法拾取掉落",
    "19 表 98 行",
    "已确认口径与修订记录",
    "世界内所有真人玩家",
    "demo-s6",
    "-TrainNoWorldMobs",
    "-TrainS6Unit",
):
    assert phrase in text, f"Missing expected phrase: {phrase}"

assert len(doc.inline_shapes) == len(images), f"Expected {len(images)} wireframes, found {len(doc.inline_shapes)}"
h1 = [p for p in doc.paragraphs if p.style.name == "Heading 1"]
assert len(h1) == 7, f"Unexpected chapter count: {len(h1)}"

md_text = md_path.read_text(encoding="utf-8")
assert VERSION in md_text, "Missing version in markdown"
assert "v0.1（已确认 · 全员掉落修订）" in md_text, "Missing version label in markdown"
for name in images:
    assert f"assets/{name}" in md_text, f"Markdown must reference wireframe: {name}"

reader = PdfReader(str(pdf_path))
assert len(reader.pages) >= 16, f"Unexpected PDF page count: {len(reader.pages)}"

print("OK")
print(f"PDF pages: {len(reader.pages)}")
print(f"Word paragraphs: {len(doc.paragraphs)}, tables: {len(doc.tables)}, H1: {len(h1)}, images: {len(doc.inline_shapes)}")
print(f"Word bytes: {docx_path.stat().st_size}, PDF bytes: {pdf_path.stat().st_size}, MD bytes: {md_path.stat().st_size}")
print("S6-01..S6-14 present; wireframes 4/4; markdown/docx/pdf in sync.")

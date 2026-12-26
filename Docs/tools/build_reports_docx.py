# -*- coding: utf-8 -*-
"""Build DOCX for S1 acceptance record and handoff doc from their Markdown sources."""
from __future__ import annotations

import importlib.util
from pathlib import Path

from docx import Document
from docx.enum.text import WD_ALIGN_PARAGRAPH, WD_TAB_ALIGNMENT
from docx.shared import Cm, Pt

TOOLS = Path(__file__).resolve().parent
DOCS = TOOLS.parent

_spec = importlib.util.spec_from_file_location("requirements_builder", TOOLS / "build_requirements_doc.py")
req = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(req)

TARGETS = [
    ("S1_验收记录", "S1 首个战斗切片  ·  验收记录"),
    ("S2_验收记录", "S2 数据与会话骨架  ·  验收记录"),
    ("S3_验收记录", "S3 联机模型与组队  ·  验收记录"),
    ("S4_验收记录", "S4 副本与 Boss 验证切片  ·  验收记录"),
    ("S5_验收记录", "S5 装备与角色养成验证切片  ·  验收记录"),
    ("S6_验收记录", "S6 大世界掉落与合成验证切片  ·  验收记录"),
    ("HANDOFF_CombatSliceB", "战斗验证切片 B  ·  交接文档"),
]


def build_docx(base: str, header_label: str):
    md_path = DOCS / f"{base}.md"
    out_path = DOCS / f"{base}.docx"
    md_text = md_path.read_text(encoding="utf-8")
    lines = md_text.splitlines()
    if lines and lines[0].startswith("# "):
        title = lines[0][2:].strip()
        body = "\n".join(lines[1:])
    else:
        title = base
        body = md_text

    doc = Document()
    section = doc.sections[0]
    section.page_width = Cm(21.0)
    section.page_height = Cm(29.7)
    section.top_margin = Cm(2.2)
    section.bottom_margin = Cm(2.0)
    section.left_margin = Cm(2.0)
    section.right_margin = Cm(2.0)
    section.header_distance = Cm(1.1)
    section.footer_distance = Cm(1.0)

    req.build_styles(doc)
    core = doc.core_properties
    core.title = title
    core.author = "个人求职作品"
    core.subject = "S1 首个战斗切片（Q1-B）"

    hp = section.header.paragraphs[0]
    hp.paragraph_format.tab_stops.add_tab_stop(Cm(17.0), WD_TAB_ALIGNMENT.RIGHT)
    r = hp.add_run(header_label)
    req.set_run_font(r, size=8.5, color=req.LIGHT_GRAY)
    req.paragraph_border(hp, side="bottom", color="D9E2EC", size=4, space=4)

    fp = section.footer.paragraphs[0]
    fp.paragraph_format.tab_stops.add_tab_stop(Cm(17.0), WD_TAB_ALIGNMENT.RIGHT)
    r = fp.add_run("个人求职作品")
    req.set_run_font(r, size=8.5, color=req.LIGHT_GRAY)
    r = fp.add_run("\t\t")
    req.set_run_font(r, size=8.5, color=req.LIGHT_GRAY)
    req.add_page_field(fp)
    req.paragraph_border(fp, side="top", color="D9E2EC", size=4, space=4)

    p = doc.add_paragraph()
    p.paragraph_format.space_after = Pt(10)
    req.add_inline(p, title, size=20, color=req.NAVY, bold_all=True)
    req.paragraph_border(p, side="bottom", color="F26B21", size=14, space=5)

    req.render_markdown(doc, body, page_break_before_chapter=False)
    req.add_footer_note(doc)
    req.normalize_xml_order(doc)
    doc.save(out_path)
    print(f"Wrote {out_path} ({out_path.stat().st_size} bytes)")


if __name__ == "__main__":
    for base, label in TARGETS:
        build_docx(base, label)

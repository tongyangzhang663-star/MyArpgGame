# -*- coding: utf-8 -*-
"""Build the S4 content/UI specification DOCX and Markdown from s4_spec_body.md."""
from __future__ import annotations

import importlib.util
from pathlib import Path

from docx import Document
from docx.enum.table import WD_TABLE_ALIGNMENT, WD_CELL_VERTICAL_ALIGNMENT
from docx.enum.text import WD_TAB_ALIGNMENT
from docx.oxml.ns import qn
from docx.oxml import OxmlElement
from docx.shared import Cm, Pt

TOOLS = Path(__file__).resolve().parent
DOCS = TOOLS.parent

spec = importlib.util.spec_from_file_location("requirements_builder", TOOLS / "build_requirements_doc.py")
req = importlib.util.module_from_spec(spec)
spec.loader.exec_module(req)

BODY = TOOLS / "s4_spec_body.md"
BASE = "S4_副本与Boss_验证切片_内容与界面规格_v0.2"
VERSION_LABEL = "v0.2（用户已确认）"


def add_headers_footers(doc: Document):
    section = doc.sections[0]
    section.different_first_page_header_footer = True

    header = section.header
    hp = header.paragraphs[0]
    hp.paragraph_format.tab_stops.add_tab_stop(Cm(17.0), WD_TAB_ALIGNMENT.RIGHT)
    r = hp.add_run("副本与 Boss 验证切片  ·  内容与界面规格")
    req.set_run_font(r, size=8.5, color=req.LIGHT_GRAY)
    r = hp.add_run("\t\tv0.2 · 用户已确认")
    req.set_run_font(r, size=8.5, color=req.LIGHT_GRAY)
    req.paragraph_border(hp, side="bottom", color="D9E2EC", size=4, space=4)

    footer = section.footer
    fp = footer.paragraphs[0]
    fp.paragraph_format.tab_stops.add_tab_stop(Cm(17.0), WD_TAB_ALIGNMENT.RIGHT)
    r = fp.add_run("个人求职作品")
    req.set_run_font(r, size=8.5, color=req.LIGHT_GRAY)
    r = fp.add_run("\t\t")
    req.set_run_font(r, size=8.5, color=req.LIGHT_GRAY)
    req.add_page_field(fp)
    req.paragraph_border(fp, side="top", color="D9E2EC", size=4, space=4)


def build_cover(doc: Document):
    def cover_p(text="", size=11, bold=False, color=req.DARK, before=0, after=0, align=None):
        p = doc.add_paragraph()
        p.paragraph_format.space_before = Pt(before)
        p.paragraph_format.space_after = Pt(after)
        p.paragraph_format.line_spacing = 1.25
        if align is not None:
            p.alignment = align
        if text:
            run = p.add_run(text)
            req.set_run_font(run, size=size, bold=bold, color=color)
        return p

    cover_p("DUNGEON & BOSS VALIDATION SLICE  ·  CONTENT & UI SPEC", 10, True, req.ORANGE, before=86, after=8)
    cover_p("副本与 Boss 验证切片", 34, True, req.NAVY, after=2)
    cover_p("内容与界面规格", 34, True, req.NAVY, after=14)

    rule = cover_p("", after=10)
    rule.paragraph_format.space_before = Pt(2)
    req.paragraph_border(rule, side="bottom", color="F26B21", size=24, space=2)

    cover_p("定位与准备 · 大世界小怪 · 三波副本 · 3 类小怪与 2 只 Boss · 检查点与团灭 · 倒地复活 · 破韧虚弱 · 通关宝箱与手动退出", 12.5, False, req.GRAY, after=4)
    cover_p("配套《四人联机共斗 ARPG 求职 Demo 需求方案》v0.4、《游戏架构与框架方案》v0.2、《S2 规格》v0.1 与《S3 规格》v0.2", 10.5, False, req.LIGHT_GRAY, after=60)

    rows = [
        ("文档版本", VERSION_LABEL),
        ("日期", "2026-12-24"),
        ("用途", "S4 开工规格与界面线框（D-14：用户确认后实现）"),
        ("范围", "S4：定位与准备 · 大世界小怪/复活点 · 三波副本与检查点 · 2 Boss/破韧 · 倒地复活与团灭 · 荣耀装等与通关宝箱 · HUD/面板"),
        ("归属", "个人求职作品 · 内部资料"),
    ]
    meta = doc.add_table(rows=0, cols=2)
    meta.alignment = WD_TABLE_ALIGNMENT.LEFT
    meta.autofit = False
    for label, value in rows:
        r = meta.add_row()
        c0, c1 = r.cells
        c0.width = Cm(3.2)
        c1.width = Cm(8.0)
        for cell in (c0, c1):
            cell.vertical_alignment = WD_CELL_VERTICAL_ALIGNMENT.CENTER
        p0 = c0.paragraphs[0]
        p0.paragraph_format.space_after = Pt(4)
        req.add_inline(p0, label, size=9.5, color=req.LIGHT_GRAY)
        p1 = c1.paragraphs[0]
        p1.paragraph_format.space_after = Pt(4)
        req.add_inline(p1, value, size=10, color=req.DARK, bold_all=True)

    cover_p("", 4, before=26, after=0)
    box = doc.add_table(rows=1, cols=1)
    box.alignment = WD_TABLE_ALIGNMENT.LEFT
    box.autofit = False
    cell = box.rows[0].cells[0]
    cell.width = Cm(17.0)
    req.shade(cell, "FFF4EC")
    tc_pr = cell._tc.get_or_add_tcPr()
    borders = OxmlElement("w:tcBorders")
    for edge, color in (("left", "F26B21"), ("top", "FFF4EC"), ("bottom", "FFF4EC"), ("right", "FFF4EC")):
        node = OxmlElement(f"w:{edge}")
        node.set(qn("w:val"), "single")
        node.set(qn("w:sz"), "18" if edge == "left" else "2")
        node.set(qn("w:space"), "0")
        node.set(qn("w:color"), color)
        borders.append(node)
    tc_pr.append(borders)
    p = cell.paragraphs[0]
    p.paragraph_format.space_before = Pt(8)
    p.paragraph_format.space_after = Pt(8)
    p.paragraph_format.left_indent = Cm(0.2)
    req.add_inline(
        p,
        "说明：本规格按 D-14 在编码前给出 S4（副本与 Boss 验证切片）的内容口径与界面线框，用户已于 2026-12-24 逐项确认，本 v0.2 作为实现与验收依据。S4 在 S1/S2/S3 已确认的行为与数值基础上落地：队伍定位与准备、大世界入口/复活点与 3 类小怪、灰盒副本 L_CombatDungeon 的三波流程（检查点/团灭/超时）、2 只独立 Boss 与破韧虚弱、倒地复活与共享次数、荣耀装等准入与修正、通关宝箱/钥匙与手动退出；第 6 节记录确认结果：大世界死亡立即按 F 复活于初始出生点、副本破韧打断 Boss 招式且虚弱期间无动作、单人与多人副本均可随时中途退出且视为放弃不获奖、其余按收窄默认执行。",
        size=9,
        color=req.GRAY,
    )
    doc.add_page_break()


def main():
    md_text = BODY.read_text(encoding="utf-8")
    md_out = [
        "# 副本与 Boss 验证切片内容与界面规格",
        "",
        "> 版本 v0.2（用户已确认） · 2026-12-24 · S4 副本与 Boss 验证切片（定位与准备 · 大世界小怪 · 三波流程/检查点/团灭 · 2 只 Boss 与破韧 · 倒地复活 · 荣耀装等/宝箱/钥匙/手动退出） · 配套主文档 v0.4 / 架构方案 v0.2 / S2 规格 v0.1 / S3 规格 v0.2",
        "",
        "> 本规格按 D-14 先规格与线框、确认后实现；用户已于 2026-12-24 逐项确认，本 v0.2 作为 S4 实现与验收依据。",
        "",
        md_text,
    ]
    (DOCS / f"{BASE}.md").write_text("\n".join(md_out), encoding="utf-8")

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
    core.title = "副本与 Boss 验证切片内容与界面规格"
    core.subject = "四人联机共斗 ARPG 求职 Demo 的 S4 副本与 Boss 验证切片规格（用户已确认）"
    core.author = "个人求职作品"
    core.keywords = "ARPG, S4, 副本, Boss, 破韧, 虚弱, 倒地复活, 检查点, 团灭, 荣耀装等, 宝箱, 界面线框"
    core.comments = "S4 规格 v0.2，用户已确认"

    add_headers_footers(doc)
    build_cover(doc)
    req.render_markdown(doc, md_text, page_break_before_chapter=False)
    req.add_footer_note(doc)

    out_docx = DOCS / f"{BASE}.docx"
    req.normalize_xml_order(doc)
    doc.save(out_docx)
    print(f"Wrote {out_docx}")
    print(f"Wrote {DOCS / (BASE + '.md')}")


if __name__ == "__main__":
    main()

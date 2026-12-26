# -*- coding: utf-8 -*-
"""Build the S6 content/UI specification DOCX and Markdown from s6_spec_body.md."""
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

BODY = TOOLS / "s6_spec_body.md"
BASE = "S6_大世界掉落与合成_内容与界面规格_v0.1"
VERSION_LABEL = "v0.1（已确认 · 全员掉落修订）"


def add_headers_footers(doc: Document):
    section = doc.sections[0]
    section.different_first_page_header_footer = True

    header = section.header
    hp = header.paragraphs[0]
    hp.paragraph_format.tab_stops.add_tab_stop(Cm(17.0), WD_TAB_ALIGNMENT.RIGHT)
    r = hp.add_run("大世界掉落与合成  ·  内容与界面规格")
    req.set_run_font(r, size=8.5, color=req.LIGHT_GRAY)
    r = hp.add_run("\t\tv0.1 · 已确认（全员掉落修订）")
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

    cover_p("WORLD DROP & SYNTHESIS SLICE  ·  CONTENT & UI SPEC", 10, True, req.ORANGE, before=86, after=8)
    cover_p("大世界掉落与合成", 34, True, req.NAVY, after=2)
    cover_p("内容与界面规格", 34, True, req.NAVY, after=14)

    rule = cover_p("", after=10)
    rule.paragraph_format.space_before = Pt(2)
    req.paragraph_border(rule, side="bottom", color="F26B21", size=24, space=2)

    cover_p("大世界击杀掉落与自动拾取 · 掉落溢出邮件与回滚 · 装备/宝石合成 P1（4 条配方） · 角色界面第 5 页签 E 合成 · 联机权威与幂等", 12.5, False, req.GRAY, after=4)
    cover_p("配套《四人联机共斗 ARPG 求职 Demo 需求方案》v0.4、《游戏架构与框架方案》v0.2、《S1 规格》v0.2、《S2 规格》v0.1、《S3 规格》v0.2、《S4 规格》v0.2 与《S5 规格》v0.1", 10.5, False, req.LIGHT_GRAY, after=60)

    rows = [
        ("文档版本", VERSION_LABEL),
        ("日期", "2026-12-26"),
        ("用途", "S6 开工规格与界面线框（D-14：已确认并按全员掉落修订）"),
        ("范围", "S6（M3 成长与掉落·第二切片）：大世界击杀掉落与自动拾取 · 溢出邮件/回滚 · 装备/宝石合成 P1 · 角色界面 E 合成页签"),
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
    p.paragraph_format.left_indent = Cm(0.3)
    req.add_inline(
        p,
        "说明：本规格按 D-14 在编码前给出 M3 剩余项 S6（大世界击杀掉落与自动拾取、掉落经济、装备/宝石合成 P1）的内容口径与界面线框。S6 在 S1–S5 已确认行为与数值基础上落地：3 类大世界小怪按 Drops.csv 新增 WorldKill 行为世界内所有真人玩家各掷一份奖励并自动入档与 HUD 提示、背包满溢出邮件与满邮箱/存档失败整次回滚、新增 Recipes.csv（4 条配方）与角色界面第 5 页签 E 合成（二次确认弹窗）、联机房主权威为每名真人玩家掷掉落并各自本地入档/幂等、数据表 19 表 98 行。S6 不升档案版本、不新增按键（角色界面 B 打开、F4 关闭，不绑定 Esc）。第 7 节记录 8 项已确认口径（第 2 项按用户要求修订为全员掉落）。",
        size=9,
        color=req.GRAY,
    )
    doc.add_page_break()


def main():
    md_text = BODY.read_text(encoding="utf-8")
    md_out = [
        "# 大世界掉落与合成内容与界面规格",
        "",
        "> 版本 v0.1（已确认 · 全员掉落修订） · 2026-12-26 · S6 大世界掉落与合成验证切片（大世界击杀掉落与自动拾取 · 掉落溢出邮件与回滚 · 装备/宝石合成 P1 · 角色界面 E 合成页签） · 配套主文档 v0.4 / 架构方案 v0.2 / S1 规格 v0.2 / S2 规格 v0.1 / S3 规格 v0.2 / S4 规格 v0.2 / S5 规格 v0.1",
        "",
        "> 本规格按 D-14 先规格与线框编写并经用户确认；S6 是主文档 v0.4 第 7 章 M3「成长与掉落」的第二个验证切片（M3-B）；第 2 项按用户 2026-12-26 要求修订为“大世界小怪被真人玩家击杀时世界内所有真人玩家均获得奖励”，第 7 节记录已确认口径。",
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
    core.title = "大世界掉落与合成内容与界面规格"
    core.subject = "四人联机共斗 ARPG 求职 Demo 的 S6 大世界掉落与合成验证切片规格（已确认 · 全员掉落修订）"
    core.author = "个人求职作品"
    core.keywords = "ARPG, S6, M3, 大世界掉落, 自动拾取, Drops, Recipes, 合成, 装备合成, 宝石合成, 合成材料, 溢出邮件, 联机权威, 角色界面, 合成页签, 界面线框"
    core.comments = "S6 规格 v0.1，已确认；大世界全员掉落修订"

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

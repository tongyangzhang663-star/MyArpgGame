# -*- coding: utf-8 -*-
"""Build the S5 content/UI specification DOCX and Markdown from s5_spec_body.md."""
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

BODY = TOOLS / "s5_spec_body.md"
BASE = "S5_装备与角色养成_内容与界面规格_v0.1"
VERSION_LABEL = "v0.1（待用户确认）"


def add_headers_footers(doc: Document):
    section = doc.sections[0]
    section.different_first_page_header_footer = True

    header = section.header
    hp = header.paragraphs[0]
    hp.paragraph_format.tab_stops.add_tab_stop(Cm(17.0), WD_TAB_ALIGNMENT.RIGHT)
    r = hp.add_run("装备与角色养成  ·  内容与界面规格")
    req.set_run_font(r, size=8.5, color=req.LIGHT_GRAY)
    r = hp.add_run("\t\tv0.1 · 待用户确认")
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

    cover_p("GEAR & CHARACTER GROWTH SLICE  ·  CONTENT & UI SPEC", 10, True, req.ORANGE, before=86, after=8)
    cover_p("装备与角色养成", 34, True, req.NAVY, after=2)
    cover_p("内容与界面规格", 34, True, req.NAVY, after=14)

    rule = cover_p("", after=10)
    rule.paragraph_format.space_before = Pt(2)
    req.paragraph_border(rule, side="bottom", color="F26B21", size=24, space=2)

    cover_p("角色四页签 · 5 槽装备与 2 套套装 · 宝石与铭文 · 武器/技能/流脉/天赋 · 属性与伤害公式 · 荣耀装等重算 · 真实宝箱奖励 · 分解/背包/邮件", 12.5, False, req.GRAY, after=4)
    cover_p("配套《四人联机共斗 ARPG 求职 Demo 需求方案》v0.4、《游戏架构与框架方案》v0.2、《S1 规格》v0.2、《S2 规格》v0.1、《S3 规格》v0.2 与《S4 规格》v0.2", 10.5, False, req.LIGHT_GRAY, after=60)

    rows = [
        ("文档版本", VERSION_LABEL),
        ("日期", "2026-12-26"),
        ("用途", "S5 开工规格与界面线框（D-14：用户确认后实现）"),
        ("范围", "S5（M3 成长与掉落·第一切片）：角色四页签 · 装备/套装/宝石/铭文 · 武器/技能/流脉/天赋 · 属性与伤害公式 · 荣耀装等重算 · 宝箱真实奖励 · 分解/背包/邮件"),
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
        "说明：本规格按 D-14 在编码前给出 S4 之后下一里程碑「M3 成长与掉落」第一切片 S5（装备与角色养成）的内容口径与界面线框。S5 在 S1–S4 已确认行为与数值基础上落地：角色界面四页签（属性/技能/装备/铭文）、2 套 10 件装备与词条浮动、套装效果（含宝石词条）、2 种宝石与 3 件铭文、武器/技能/流脉/固定天赋与二选一天赋、19 项属性汇总与主文档 3.3 伤害公式接入、当前/历史最高荣耀装等重算、宝箱奖励由占位升级为真实装备/宝石/货币/材料、分解、背包与系统邮件、档案 v3 迁移与 3 张新数据表。第 7 节列出 12 项待用户确认事项（含建议默认）；用户确认前不编码。",
        size=9,
        color=req.GRAY,
    )
    doc.add_page_break()


def main():
    md_text = BODY.read_text(encoding="utf-8")
    md_out = [
        "# 装备与角色养成内容与界面规格",
        "",
        "> 版本 v0.1（待用户确认） · 2026-12-26 · S5 装备与角色养成验证切片（角色四页签 · 5 槽装备与 2 套套装 · 宝石与铭文 · 武器/技能/流脉/天赋 · 属性与伤害公式 · 荣耀装等重算 · 真实宝箱奖励 · 分解/背包/邮件） · 配套主文档 v0.4 / 架构方案 v0.2 / S1 规格 v0.2 / S2 规格 v0.1 / S3 规格 v0.2 / S4 规格 v0.2",
        "",
        "> 本规格按 D-14 先规格与线框、用户确认后实现；S5 是主文档 v0.4 第 7 章 M3「成长与掉落」的第一个验证切片（M3-A）；第 7 节列出待用户确认事项，确认后以 v0.2 作为实现与验收依据。",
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
    core.title = "装备与角色养成内容与界面规格"
    core.subject = "四人联机共斗 ARPG 求职 Demo 的 S5 装备与角色养成验证切片规格（待用户确认）"
    core.author = "个人求职作品"
    core.keywords = "ARPG, S5, M3, 装备, 套装, 宝石, 铭文, 流脉, 天赋, 伤害公式, 荣耀装等, 宝箱, 背包, 邮件, 角色界面, 四页签, 界面线框"
    core.comments = "S5 规格 v0.1，待用户确认"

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

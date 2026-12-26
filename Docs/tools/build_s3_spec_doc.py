# -*- coding: utf-8 -*-
"""Build the S3 content/UI specification DOCX and Markdown from s3_spec_body.md."""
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

BODY = TOOLS / "s3_spec_body.md"
BASE = "S3_联机模型与组队_内容与界面规格_v0.2"
VERSION_LABEL = "v0.2（用户已确认）"


def add_headers_footers(doc: Document):
    section = doc.sections[0]
    section.different_first_page_header_footer = True

    header = section.header
    hp = header.paragraphs[0]
    hp.paragraph_format.tab_stops.add_tab_stop(Cm(17.0), WD_TAB_ALIGNMENT.RIGHT)
    r = hp.add_run("联机模型与组队  ·  内容与界面规格")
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

    cover_p("CO-OP MODEL & PARTY SYSTEM  ·  CONTENT & UI SPEC", 10, True, req.ORANGE, before=86, after=8)
    cover_p("联机模型与组队", 34, True, req.NAVY, after=2)
    cover_p("内容与界面规格", 34, True, req.NAVY, after=14)

    rule = cover_p("", after=10)
    rule.paragraph_format.space_before = Pt(2)
    req.paragraph_border(rule, side="bottom", color="F26B21", size=24, space=2)

    cover_p("房主存档共享进度 · 档案 v2 · 大世界分片与虚影轻量代理 · 本地模拟组队平台 · AI 队友相互复活 · HUD/面板增补", 13, False, req.GRAY, after=4)
    cover_p("配套《四人联机共斗 ARPG 求职 Demo 需求方案》v0.4、《游戏架构与框架方案》v0.2 与《数据与会话骨架内容与界面规格》v0.1", 10.5, False, req.LIGHT_GRAY, after=60)

    rows = [
        ("文档版本", VERSION_LABEL),
        ("日期", "2026-12-24"),
        ("用途", "S3 开工规格与界面线框（D-14：用户已确认）"),
        ("范围", "S3：联机模型 · 房主存档进度 · 档案 v2 · 分片 DS 与虚影轻量代理 · 组队平台 · AI 队友相互复活"),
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
        "说明：本规格是 S3（联机模型与组队）的规格与界面线框，已按用户 2026-12-24 确认更新为 v0.2：每个人可自建队伍让其他人加入自己的进度；加入队伍直接进入房主存档；组队平台做本地模拟招募/匹配；大世界按区域/人数分片、每片 DS 承载 N 名玩家，非本队玩家以轻量虚影代理呈现，交互申请经 RPC 校验后建 Party 再转实体；AI 队友做跟随 + 普攻 + Q 技能 + 与玩家相互复活；进度口径、local_teams 机制与新增第 13 张表 Companions.csv 均已确认。",
        size=9,
        color=req.GRAY,
    )
    doc.add_page_break()


def main():
    md_text = BODY.read_text(encoding="utf-8")
    md_out = [
        "# 联机模型与组队内容与界面规格",
        "",
        "> 版本 v0.2（用户已确认） · 2026-12-24 · S3 联机模型与组队（房主存档共享进度 · 档案 v2 · 大世界分片与虚影轻量代理 · 本地模拟组队平台 · AI 队友相互复活） · 配套主文档 v0.4 / 架构方案 v0.2 / S2 规格 v0.1",
        "",
        "> 本规格按 D-14 先规格与线框、确认后实现；用户已于 2026-12-24 确认全部口径（自建队伍/加入即进房主存档/本地模拟平台/进度口径/分片 DS+虚影轻量代理/RPC 校验建 Party 转实体/AI 与玩家相互复活/local_teams 与 Companions.csv），作为 S3 实现与验收依据。",
        "",
        "> **S4 更新（2026-12-25）**：S4 规格 v0.2 新增第 14 张数据表 `BossSkills.csv`、第 15 张 `Dungeons.csv`（并扩展 `Enemies/Bosses/Skills/Roles/Drops`），`UTrainGameData` 现加载 15 张表、40 行；本文中“13 张表”的表述自 S4 起为 15 张，S3 新增的 `Companions.csv` 字段与 AI/队伍行为保持不变。详见 `Docs/S4_副本与Boss_验证切片_内容与界面规格_v0.2.md`、`Docs/S4_验收记录.md`。",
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
    core.title = "联机模型与组队内容与界面规格"
    core.subject = "四个联机共斗 ARPG 求职 Demo 的 S3 联机模型与组队规格"
    core.author = "个人求职作品"
    core.keywords = "ARPG, S3, 联机, 组队, 虚影轻量代理, 大世界分片, AI 队友相互复活, 房主存档, 界面线框"
    core.comments = "S3 规格 v0.2，用户已确认"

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

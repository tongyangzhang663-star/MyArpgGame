# -*- coding: utf-8 -*-
"""Build the Markdown and Word deliverable from requirements_body.md.

Usage:
    python build_requirements_doc.py
    python build_requirements_doc.py --toc-pages toc_pages.json

The optional TOC page map is a JSON object mapping chapter title -> PDF page
number. It is produced after a first PDF render and only affects TOC labels.
"""
from __future__ import annotations

import json
import re
import sys
from pathlib import Path

from docx import Document
from docx.enum.section import WD_SECTION
from docx.enum.table import WD_CELL_VERTICAL_ALIGNMENT, WD_ROW_HEIGHT_RULE, WD_TABLE_ALIGNMENT
from docx.enum.text import WD_ALIGN_PARAGRAPH, WD_BREAK, WD_LINE_SPACING, WD_TAB_ALIGNMENT, WD_TAB_LEADER
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Cm, Pt, RGBColor

ROOT = Path(__file__).resolve().parent
BODY = ROOT / "requirements_body_v04.md"
DOCS = ROOT.parent
BASE = "四人联机ARPG_需求方案_v0.4"

NAVY = RGBColor(0x1F, 0x3A, 0x5F)
ORANGE = RGBColor(0xF2, 0x6B, 0x21)
GRAY = RGBColor(0x5B, 0x66, 0x77)
LIGHT_GRAY = RGBColor(0x8A, 0x94, 0xA6)
DARK = RGBColor(0x22, 0x2B, 0x36)
WHITE = RGBColor(0xFF, 0xFF, 0xFF)
FONT_CN = "Microsoft YaHei"
FONT_CODE = "Consolas"

WIDTH_PRESETS = {
    ("编号", "操作", "通过标准"): [10, 32, 58],
    ("对象", "数量", "S2 形态", "通过标准"): [13, 8, 42, 37],
    ("对象", "数量", "S3 形态", "通过标准"): [16, 8, 38, 38],
    ("分区", "位置", "显示内容", "S2 约定"): [8, 12, 38, 42],
    ("分区", "位置", "显示内容", "S3 约定"): [10, 10, 36, 44],
    ("字段", "含义", "默认值（阿木/小满/小禾）"): [22, 38, 40],
    ("编号", "需求", "优先级", "验收要点"): [8, 25, 9, 58],
    ("编号", "类别", "目标与验收条件", "验证方式"): [10, 10, 58, 22],
    ("编号", "风险", "概率/影响", "应对"): [8, 27, 11, 54],
    ("编号", "决策问题", "已确认口径", "影响/后续"): [8, 19, 40, 33],
    ("编号", "场景", "操作与预期", "证据"): [8, 14, 48, 30],
    ("决策点", "方案 A", "方案 B", "结论与理由"): [11, 26, 20, 43],
    ("体验支柱", "设计含义", "验收信号"): [16, 48, 36],
    ("模块", "MVP 包含", "MVP 不包含"): [16, 52, 32],
    ("阶段", "周次", "主要交付", "出关口"): [14, 8, 40, 38],
    ("类别", "Demo 包含", "Demo 不包含"): [16, 52, 32],
    ("内容项", "Demo 下限", "说明"): [18, 14, 68],
    ("阶段", "目标", "主要交付", "出关口"): [16, 20, 34, 30],
    ("波次", "内容", "检查点"): [10, 52, 38],
    ("定位", "增益", "范围"): [14, 56, 30],
    ("成长线", "内容", "Demo 边界"): [14, 48, 38],
    ("规则", "Demo 处理"): [24, 76],
    ("验证项", "验证内容", "通过标准", "失败应对"): [14, 36, 25, 25],
    ("序号", "事项", "产出", "截止"): [6, 20, 50, 24],
    ("操作", "默认键位", "规则"): [14, 16, 70],
    ("房间", "内容", "检查点"): [14, 60, 26],
    ("英雄（暂名）", "定位", "核心职责", "团队价值", "上手难度"): [12, 12, 24, 40, 12],
    ("内容项", "MVP 下限", "说明"): [18, 14, 68],
    ("版本", "主题", "主要新增（非承诺，需复盘）"): [8, 16, 76],
    ("角色", "人数", "主要职责"): [20, 8, 72],
    ("层", "职责", "关键约束"): [14, 50, 36],
    ("阶段", "目标时长", "说明"): [16, 14, 70],
    ("成长线", "内容", "MVP 边界"): [14, 48, 38],
    ("难度", "首通奖励", "重复通关奖励"): [10, 45, 45],
    ("规则", "设计"): [14, 86],
    ("优先级", "定义", "处理规则"): [8, 30, 62],
    ("版本", "日期", "变更", "状态"): [8, 12, 60, 20],
    ("关键词", "说明"): [24, 76],
    ("对象", "数量", "S2 形态", "通过标准"): [13, 8, 42, 37],
    ("编号", "表（文件名）", "关键字段", "S2 行与初始值"): [8, 15, 37, 40],
    ("文件", "路径（相对项目 Saved 目录）", "说明"): [10, 38, 52],
    ("分区", "位置", "显示内容", "S2 约定"): [8, 12, 38, 42],
    ("编号", "操作", "通过标准"): [8, 36, 56],
    ("编号", "结果", "证据 / 备注"): [8, 17, 75],
    ("表", "默认行数", "说明"): [27, 10, 63],
    ("用例", "角色 / 结果", "断言数", "日志"): [13, 29, 10, 48],
}


# --------------------------------------------------------------------------
# low-level XML helpers
# --------------------------------------------------------------------------
def set_run_font(run, name: str = FONT_CN, size: float | None = None,
                 bold: bool | None = None, color: RGBColor | None = None):
    run.font.name = name
    rpr = run._element.get_or_add_rPr()
    rfonts = rpr.find(qn("w:rFonts"))
    if rfonts is None:
        rfonts = OxmlElement("w:rFonts")
        rpr.insert(0, rfonts)
    rfonts.set(qn("w:ascii"), name)
    rfonts.set(qn("w:hAnsi"), name)
    rfonts.set(qn("w:eastAsia"), name)
    rfonts.set(qn("w:cs"), name)
    if size is not None:
        run.font.size = Pt(size)
    if bold is not None:
        run.bold = bold
    if color is not None:
        run.font.color.rgb = color
    return run


def style_font(style, name: str = FONT_CN, size: float | None = None,
               bold: bool | None = None, color: RGBColor | None = None):
    style.font.name = name
    rpr = style.element.get_or_add_rPr()
    rfonts = rpr.find(qn("w:rFonts"))
    if rfonts is None:
        rfonts = OxmlElement("w:rFonts")
        rpr.insert(0, rfonts)
    for attr in ("w:ascii", "w:hAnsi", "w:eastAsia", "w:cs"):
        rfonts.set(qn(attr), name)
    if size is not None:
        style.font.size = Pt(size)
    if bold is not None:
        style.font.bold = bold
    if color is not None:
        style.font.color.rgb = color


def shade(cell, fill: str):
    tc_pr = cell._tc.get_or_add_tcPr()
    shd = OxmlElement("w:shd")
    shd.set(qn("w:val"), "clear")
    shd.set(qn("w:color"), "auto")
    shd.set(qn("w:fill"), fill)
    tc_pr.append(shd)


def set_cell_margins(table, top=70, bottom=70, left=100, right=100):
    tbl_pr = table._tbl.tblPr
    mar = OxmlElement("w:tblCellMar")
    for side, value in (("top", top), ("left", left), ("bottom", bottom), ("right", right)):
        node = OxmlElement(f"w:{side}")
        node.set(qn("w:w"), str(value))
        node.set(qn("w:type"), "dxa")
        mar.append(node)
    tbl_pr.append(mar)


def set_table_borders(table, color: str = "D9E2EC", size: int = 6):
    tbl_pr = table._tbl.tblPr
    borders = OxmlElement("w:tblBorders")
    for edge in ("top", "left", "bottom", "right", "insideH", "insideV"):
        node = OxmlElement(f"w:{edge}")
        node.set(qn("w:val"), "single")
        node.set(qn("w:sz"), str(size))
        node.set(qn("w:space"), "0")
        node.set(qn("w:color"), color)
        borders.append(node)
    tbl_pr.append(borders)


def set_table_fixed(table, col_widths_cm: list[float]):
    table.autofit = False
    tbl_pr = table._tbl.tblPr
    layout = tbl_pr.find(qn("w:tblLayout"))
    if layout is None:
        layout = OxmlElement("w:tblLayout")
        tbl_pr.append(layout)
    layout.set(qn("w:type"), "fixed")
    width = tbl_pr.find(qn("w:tblW"))
    if width is None:
        width = OxmlElement("w:tblW")
        tbl_pr.append(width)
    width.set(qn("w:w"), str(int(sum(col_widths_cm) / 2.54 * 1440)))
    width.set(qn("w:type"), "dxa")
    for row in table.rows:
        for idx, cell in enumerate(row.cells):
            cell.width = Cm(col_widths_cm[idx])
    for idx, col in enumerate(table.columns):
        col.width = Cm(col_widths_cm[idx])


def set_repeat_header(row):
    tr_pr = row._tr.get_or_add_trPr()
    node = OxmlElement("w:tblHeader")
    node.set(qn("w:val"), "true")
    tr_pr.append(node)


def set_cant_split(row):
    tr_pr = row._tr.get_or_add_trPr()
    node = OxmlElement("w:cantSplit")
    node.set(qn("w:val"), "true")
    tr_pr.append(node)


def paragraph_border(paragraph, side="bottom", color="F26B21", size=18, space=6):
    p_pr = paragraph._p.get_or_add_pPr()
    borders = p_pr.find(qn("w:pBdr"))
    if borders is None:
        borders = OxmlElement("w:pBdr")
        p_pr.append(borders)
    node = OxmlElement(f"w:{side}")
    node.set(qn("w:val"), "single")
    node.set(qn("w:sz"), str(size))
    node.set(qn("w:space"), str(space))
    node.set(qn("w:color"), color)
    borders.append(node)


def paragraph_shading(paragraph, fill: str):
    p_pr = paragraph._p.get_or_add_pPr()
    shd = OxmlElement("w:shd")
    shd.set(qn("w:val"), "clear")
    shd.set(qn("w:color"), "auto")
    shd.set(qn("w:fill"), fill)
    p_pr.append(shd)


def add_page_field(paragraph, size=8.5, color=LIGHT_GRAY):
    run = paragraph.add_run("第 ")
    set_run_font(run, size=size, color=color)
    run = paragraph.add_run()
    set_run_font(run, size=size, color=color)
    fld_begin = OxmlElement("w:fldChar")
    fld_begin.set(qn("w:fldCharType"), "begin")
    instr = OxmlElement("w:instrText")
    instr.set(qn("xml:space"), "preserve")
    instr.text = " PAGE "
    fld_sep = OxmlElement("w:fldChar")
    fld_sep.set(qn("w:fldCharType"), "separate")
    text = OxmlElement("w:t")
    text.text = "1"
    fld_end = OxmlElement("w:fldChar")
    fld_end.set(qn("w:fldCharType"), "end")
    run._r.append(fld_begin)
    run._r.append(instr)
    run._r.append(fld_sep)
    run._r.append(text)
    run._r.append(fld_end)
    run = paragraph.add_run(" 页")
    set_run_font(run, size=size, color=color)


def add_inline(paragraph, text: str, size: float | None = None, color: RGBColor | None = None,
               bold_all: bool = False):
    """Add text supporting **bold** and `code` inline markup."""
    pattern = re.compile(r"(\*\*.+?\*\*|`[^`]+`)")
    for token in pattern.split(text):
        if not token:
            continue
        if token.startswith("**") and token.endswith("**") and len(token) > 4:
            run = paragraph.add_run(token[2:-2].replace("`", ""))
            set_run_font(run, size=size, bold=True, color=color or DARK)
        elif token.startswith("`") and token.endswith("`") and len(token) > 2:
            run = paragraph.add_run(token[1:-1])
            set_run_font(run, name=FONT_CODE, size=(size or 10) - 0.5, color=RGBColor(0xB4, 0x3D, 0x0B))
        else:
            run = paragraph.add_run(token)
            set_run_font(run, size=size, bold=bold_all or None, color=color or DARK)
    return paragraph


# --------------------------------------------------------------------------
# styles
# --------------------------------------------------------------------------
def build_styles(doc: Document):
    styles = doc.styles
    normal = styles["Normal"]
    style_font(normal, size=10.5, color=DARK)
    pf = normal.paragraph_format
    pf.line_spacing = 1.4
    pf.space_before = Pt(0)
    pf.space_after = Pt(5)

    specs = {
        "Heading 1": (18, True, NAVY, 0, 12),
        "Heading 2": (13.5, True, NAVY, 14, 6),
        "Heading 3": (11.5, True, ORANGE, 10, 4),
    }
    for name, (size, bold, color, before, after) in specs.items():
        st = styles[name]
        style_font(st, size=size, bold=bold, color=color)
        st.paragraph_format.space_before = Pt(before)
        st.paragraph_format.space_after = Pt(after)
        st.paragraph_format.keep_with_next = True
        st.paragraph_format.line_spacing = 1.15

    for name, size, bold, color in (
        ("Title", 30, True, NAVY),
        ("Subtitle", 12, False, GRAY),
    ):
        st = styles[name]
        style_font(st, size=size, bold=bold, color=color)

    bullet = styles.add_style("Body Bullet", 1)  # WD_STYLE_TYPE.PARAGRAPH
    style_font(bullet, size=10.5, color=DARK)
    bullet.paragraph_format.left_indent = Cm(0.62)
    bullet.paragraph_format.first_line_indent = Cm(-0.38)
    bullet.paragraph_format.space_after = Pt(1)
    bullet.paragraph_format.line_spacing = 1.25

    quote = styles.add_style("Body Quote", 1)
    style_font(quote, size=10, color=GRAY)
    quote.paragraph_format.left_indent = Cm(0.35)
    quote.paragraph_format.space_before = Pt(4)
    quote.paragraph_format.space_after = Pt(7)
    quote.paragraph_format.line_spacing = 1.35

    code = styles.add_style("Code Block", 1)
    style_font(code, name=FONT_CODE, size=8.5, color=RGBColor(0x2D, 0x3A, 0x4A))
    code.paragraph_format.left_indent = Cm(0.3)
    code.paragraph_format.right_indent = Cm(0.3)
    code.paragraph_format.space_before = Pt(5)
    code.paragraph_format.space_after = Pt(8)
    code.paragraph_format.line_spacing = 1.15

    caption = styles.add_style("Table Caption", 1)
    style_font(caption, size=8.5, color=LIGHT_GRAY)

    toc_title = styles.add_style("TOC Title", 1)
    style_font(toc_title, size=24, bold=True, color=NAVY)
    toc_title.paragraph_format.space_before = Pt(0)
    toc_title.paragraph_format.space_after = Pt(4)

    toc_item = styles.add_style("TOC Item", 1)
    style_font(toc_item, size=11, color=DARK)
    toc_item.paragraph_format.space_before = Pt(6)
    toc_item.paragraph_format.space_after = Pt(2)
    toc_item.paragraph_format.line_spacing = 1.2


PPR_ORDER = (
    "pStyle", "keepNext", "keepLines", "pageBreakBefore", "framePr", "widowControl",
    "numPr", "suppressLineNumbers", "pBdr", "shd", "tabs", "suppressAutoHyphens",
    "kinsoku", "wordWrap", "overflowPunct", "topLinePunct", "autoSpaceDE",
    "autoSpaceDN", "bidi", "adjustRightInd", "snapToGrid", "spacing", "ind",
    "contextualSpacing", "mirrorIndents", "suppressOverlap", "jc", "textDirection",
    "textAlignment", "textboxTightWrap", "outlineLvl", "divId", "cnfStyle",
    "rPr", "sectPr", "pPrChange",
)
RPR_ORDER = (
    "rStyle", "rFonts", "b", "bCs", "i", "iCs", "caps", "smallCaps", "strike",
    "dstrike", "outline", "shadow", "emboss", "imprint", "noProof", "snapToGrid",
    "vanish", "webHidden", "color", "spacing", "w", "kern", "position", "sz",
    "szCs", "highlight", "u", "effect", "bdr", "shd", "fitText", "vertAlign",
    "rtl", "cs", "em", "lang", "eastAsianLayout", "specVanish", "oMath",
)
TCPR_ORDER = (
    "cnfStyle", "tcW", "gridSpan", "hMerge", "vMerge", "tcBorders", "shd",
    "noWrap", "tcMar", "textDirection", "tcFitText", "vAlign", "hideMark",
    "headers", "cellIns", "cellDel", "cellMerge", "tcPrChange",
)
TBLPR_ORDER = (
    "tblStyle", "tblpPr", "tblOverlap", "bidiVisual", "tblStyleRowBandSize",
    "tblStyleColBandSize", "tblW", "jc", "tblCellSpacing", "tblInd", "tblBorders",
    "shd", "tblLayout", "tblCellMar", "tblLook", "tblCaption", "tblDescription",
    "tblPrChange",
)


def reorder_children(root, tag: str, order: tuple[str, ...]):
    index = {name: pos for pos, name in enumerate(order)}
    for node in list(root.iter(qn(tag))):
        children = list(node)
        children.sort(key=lambda child: index.get(child.tag.split("}")[-1], len(order)))
        for child in children:
            node.remove(child)
        for child in children:
            node.append(child)


def normalize_xml_order(doc: Document):
    roots = [doc.element, doc.styles.element]
    for section in doc.sections:
        roots.extend([section.header._element, section.footer._element])
    for root in roots:
        reorder_children(root, "w:pPr", PPR_ORDER)
        reorder_children(root, "w:rPr", RPR_ORDER)
        reorder_children(root, "w:tcPr", TCPR_ORDER)
        reorder_children(root, "w:tblPr", TBLPR_ORDER)


# --------------------------------------------------------------------------
# markdown parsing / rendering
# --------------------------------------------------------------------------
def is_table_separator(line: str) -> bool:
    return bool(re.fullmatch(r"\|?\s*:?-{2,}:?\s*(\|\s*:?-{2,}:?\s*)+\|?", line.strip()))


def split_row(line: str) -> list[str]:
    s = line.strip()
    if s.startswith("|"):
        s = s[1:]
    if s.endswith("|"):
        s = s[:-1]
    return [part.strip() for part in s.split("|")]


def column_widths(headers: list[str], rows: list[list[str]]) -> list[float]:
    key = tuple(headers)
    if key in WIDTH_PRESETS:
        weights = WIDTH_PRESETS[key]
    else:
        avg = []
        for idx, header in enumerate(headers):
            lengths = [len(header)] + [len(r[idx]) if idx < len(r) else 0 for r in rows]
            avg.append(min(60, sum(lengths) / len(lengths)))
        weights = [max(10, min(v, 60)) for v in avg]
    total = sum(weights)
    available = 17.0  # A4 21cm - 2 * 2cm margins
    return [available * w / total for w in weights]


def add_markdown_table(doc: Document, headers: list[str], rows: list[list[str]]):
    cols = len(headers)
    compact = tuple(headers) == ("编号", "决策问题", "已确认口径", "影响/后续")
    table = doc.add_table(rows=1, cols=cols)
    table.style = "Table Grid"
    table.alignment = WD_TABLE_ALIGNMENT.CENTER
    set_table_borders(table)
    set_cell_margins(table, top=35 if compact else 70, bottom=35 if compact else 70)
    widths = column_widths(headers, rows)
    set_table_fixed(table, widths)

    header_row = table.rows[0]
    set_repeat_header(header_row)
    set_cant_split(header_row)
    header_row.height = Cm(0.64 if compact else 0.72)
    header_row.height_rule = WD_ROW_HEIGHT_RULE.AT_LEAST
    for idx, text in enumerate(headers):
        cell = header_row.cells[idx]
        shade(cell, "1F3A5F")
        cell.vertical_alignment = WD_CELL_VERTICAL_ALIGNMENT.CENTER
        p = cell.paragraphs[0]
        p.alignment = WD_ALIGN_PARAGRAPH.LEFT
        p.paragraph_format.space_after = Pt(0)
        p.paragraph_format.line_spacing = 1.15
        add_inline(p, text, size=8.8 if compact else 9, color=WHITE, bold_all=True)

    for r_idx, row in enumerate(rows):
        tr = table.add_row()
        set_cant_split(tr)
        for c_idx in range(cols):
            text = row[c_idx] if c_idx < len(row) else ""
            cell = tr.cells[c_idx]
            cell.vertical_alignment = WD_CELL_VERTICAL_ALIGNMENT.CENTER
            if r_idx % 2 == 1:
                shade(cell, "F5F7FA")
            p = cell.paragraphs[0]
            p.paragraph_format.space_after = Pt(0)
            p.paragraph_format.line_spacing = 1.12 if compact else 1.22
            add_inline(p, text, size=8.4 if compact else 8.8, color=DARK)
    # small gap after table
    gap = doc.add_paragraph()
    gap.paragraph_format.space_before = Pt(0)
    gap.paragraph_format.space_after = Pt(2)
    gap.paragraph_format.line_spacing = 0.6
    for run in gap.runs:
        run.font.size = Pt(2)
    return table


def build_cover(doc: Document):
    def cover_p(text="", size=11, bold=False, color=DARK, before=0, after=0, align=None):
        p = doc.add_paragraph()
        p.paragraph_format.space_before = Pt(before)
        p.paragraph_format.space_after = Pt(after)
        p.paragraph_format.line_spacing = 1.25
        if align is not None:
            p.alignment = align
        if text:
            run = p.add_run(text)
            set_run_font(run, size=size, bold=bold, color=color)
        return p

    cover_p("PRODUCT REQUIREMENTS DOCUMENT  ·  JOB DEMO", 10, True, ORANGE, before=86, after=8)
    cover_p("四人联机共斗 ARPG", 34, True, NAVY, after=2)
    cover_p("求职 Demo 需求方案", 34, True, NAVY, after=14)

    rule = cover_p("", after=10)
    rule.paragraph_format.space_before = Pt(2)
    paragraph_border(rule, side="bottom", color="F26B21", size=24, space=2)

    cover_p("第三人称 · 1–4 人本地联机 · 战斗切片 · 装备成长", 13, False, GRAY, after=4)
    cover_p("以《王者荣耀：世界》的品类结构为参考的原创求职作品", 10.5, False, LIGHT_GRAY, after=60)

    rows = [
        ("文档版本", "v0.4（基线确认版）"),
        ("日期", "2026-12-23"),
        ("范围", "战斗切片求职 Demo（P0 / P1 分级）"),
        ("平台", "Windows PC · UE 5.9 · 本地联机测试"),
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
        add_inline(p0, label, size=9.5, color=LIGHT_GRAY)
        p1 = c1.paragraphs[0]
        p1.paragraph_format.space_after = Pt(4)
        add_inline(p1, value, size=10, color=DARK, bold_all=True)

    cover_p("", 4, before=26, after=0)
    box = doc.add_table(rows=1, cols=1)
    box.alignment = WD_TABLE_ALIGNMENT.LEFT
    box.autofit = False
    cell = box.rows[0].cells[0]
    cell.width = Cm(17.0)
    shade(cell, "FFF4EC")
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
    add_inline(
        p,
        "说明：本文档只借鉴第三人称动作、英雄技能与多人共斗的品类结构，不复刻任何第三方 IP、角色、名称、美术、界面或关卡。本 Demo 以战斗和装备循环验证为目标，不追求内容完整度；未确认授权的参考资产不得进入可分发构建。",
        size=9,
        color=GRAY,
    )
    doc.add_page_break()


def build_toc(doc: Document, chapters: list[str], page_map: dict[str, str]):
    p = doc.add_paragraph(style="TOC Title")
    p.add_run("目录")
    small = doc.add_paragraph()
    small.paragraph_format.space_after = Pt(4)
    r = small.add_run("CONTENTS")
    set_run_font(r, size=9, bold=True, color=ORANGE)
    rule = doc.add_paragraph()
    rule.paragraph_format.space_after = Pt(18)
    paragraph_border(rule, side="bottom", color="D9E2EC", size=8, space=1)

    for title in chapters:
        p = doc.add_paragraph(style="TOC Item")
        p.paragraph_format.tab_stops.add_tab_stop(Cm(16.7), WD_TAB_ALIGNMENT.RIGHT, WD_TAB_LEADER.DOTS)
        r = p.add_run(title)
        set_run_font(r, size=11, color=DARK)
        r = p.add_run("\t" + page_map.get(title, "–"))
        set_run_font(r, size=10, color=LIGHT_GRAY)
    doc.add_page_break()


def add_headers_footers(doc: Document):
    section = doc.sections[0]
    section.different_first_page_header_footer = True

    header = section.header
    hp = header.paragraphs[0]
    hp.paragraph_format.tab_stops.add_tab_stop(Cm(17.0), WD_TAB_ALIGNMENT.RIGHT)
    r = hp.add_run("四人联机共斗 ARPG  ·  需求方案")
    set_run_font(r, size=8.5, color=LIGHT_GRAY)
    r = hp.add_run("\t\tv0.4 · 基线确认")
    set_run_font(r, size=8.5, color=LIGHT_GRAY)
    paragraph_border(hp, side="bottom", color="D9E2EC", size=4, space=4)

    footer = section.footer
    fp = footer.paragraphs[0]
    fp.paragraph_format.tab_stops.add_tab_stop(Cm(17.0), WD_TAB_ALIGNMENT.RIGHT)
    r = fp.add_run("个人求职作品")
    set_run_font(r, size=8.5, color=LIGHT_GRAY)
    r = fp.add_run("\t\t")
    set_run_font(r, size=8.5, color=LIGHT_GRAY)
    add_page_field(fp)
    paragraph_border(fp, side="top", color="D9E2EC", size=4, space=4)


def render_markdown(doc: Document, text: str, page_break_before_chapter: bool = True) -> list[str]:
    lines = text.splitlines()
    chapters: list[str] = []
    i = 0
    while i < len(lines):
        line = lines[i]
        stripped = line.strip()
        if not stripped:
            i += 1
            continue
        image = re.match(r"^!\[(.*?)\]\((.+?)\)$", stripped)
        if image:
            image_path = (DOCS / image.group(2)).resolve()
            picture_p = doc.add_paragraph()
            picture_p.alignment = WD_ALIGN_PARAGRAPH.CENTER
            picture_p.paragraph_format.space_before = Pt(6)
            picture_p.paragraph_format.space_after = Pt(3)
            picture_p.add_run().add_picture(str(image_path), width=Cm(16.4))
            caption_p = doc.add_paragraph()
            caption_p.alignment = WD_ALIGN_PARAGRAPH.CENTER
            caption_p.paragraph_format.space_after = Pt(10)
            add_inline(caption_p, image.group(1), size=9, color=LIGHT_GRAY)
            i += 1
            continue
        if stripped.startswith("```"):
            code_lines = []
            i += 1
            while i < len(lines) and not lines[i].strip().startswith("```"):
                code_lines.append(lines[i])
                i += 1
            i += 1
            p = doc.add_paragraph(style="Code Block")
            paragraph_shading(p, "F5F7FA")
            paragraph_border(p, side="left", color="F26B21", size=18, space=6)
            for idx, cl in enumerate(code_lines):
                if idx:
                    p.add_run().add_break()
                r = p.add_run(cl)
                set_run_font(r, name=FONT_CODE, size=8.5, color=RGBColor(0x2D, 0x3A, 0x4A))
            continue
        if stripped.startswith("|") and i + 1 < len(lines) and is_table_separator(lines[i + 1]):
            headers = split_row(stripped)
            i += 2
            rows = []
            while i < len(lines) and lines[i].strip().startswith("|"):
                rows.append(split_row(lines[i]))
                i += 1
            add_markdown_table(doc, headers, rows)
            continue
        m = re.match(r"^(#{2,3})\s+(.*)$", stripped)
        if m:
            # The body uses ## for chapters and ### for sections.
            level = len(m.group(1)) - 1
            title = m.group(2).strip()
            if level == 1:
                chapters.append(title)
            p = doc.add_paragraph(style=f"Heading {level}")
            if level == 1:
                if page_break_before_chapter and chapters and len(chapters) > 1:
                    p.paragraph_format.page_break_before = True
                # chapter kicker / number accent
                add_inline(p, title, size={1: 18, 2: 13.5, 3: 11.5}[level], color=NAVY if level < 3 else ORANGE)
                if level == 1:
                    paragraph_border(p, side="bottom", color="F26B21", size=14, space=5)
            elif level == 2:
                add_inline(p, title, size=13.5, color=NAVY)
            else:
                add_inline(p, title, size=11.5, color=ORANGE)
            i += 1
            continue
        if stripped.startswith(">"):
            quote_text = stripped.lstrip(">").strip()
            p = doc.add_paragraph(style="Body Quote")
            paragraph_border(p, side="left", color="F26B21", size=18, space=8)
            shade_fill = "FFF7F0"
            paragraph_shading(p, shade_fill)
            p.paragraph_format.left_indent = Cm(0.45)
            add_inline(p, quote_text, size=9.8, color=GRAY)
            i += 1
            continue
        m = re.match(r"^-\s+(.*)$", stripped)
        if m:
            p = doc.add_paragraph(style="Body Bullet")
            r = p.add_run("•  ")
            set_run_font(r, size=10, color=ORANGE, bold=True)
            add_inline(p, m.group(1), size=10.5, color=DARK)
            i += 1
            continue
        m = re.match(r"^(\d+)\.\s+(.*)$", stripped)
        if m:
            p = doc.add_paragraph()
            p.paragraph_format.left_indent = Cm(0.62)
            p.paragraph_format.first_line_indent = Cm(-0.42)
            p.paragraph_format.space_after = Pt(1)
            p.paragraph_format.line_spacing = 1.25
            r = p.add_run(f"{m.group(1)}. ")
            set_run_font(r, size=10, color=ORANGE, bold=True)
            add_inline(p, m.group(2), size=10.5, color=DARK)
            i += 1
            continue
        # plain paragraph
        p = doc.add_paragraph()
        add_inline(p, stripped, size=10.5, color=DARK)
        i += 1
    return chapters


def add_footer_note(doc: Document):
    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.space_before = Pt(26)
    paragraph_border(p, side="top", color="D9E2EC", size=4, space=6)
    r = p.add_run("— 文档结束 —")
    set_run_font(r, size=8.5, color=LIGHT_GRAY)


def main():
    toc_pages_path = None
    if "--toc-pages" in sys.argv:
        idx = sys.argv.index("--toc-pages")
        if idx + 1 < len(sys.argv):
            toc_pages_path = Path(sys.argv[idx + 1])
    page_map: dict[str, str] = {}
    if toc_pages_path and toc_pages_path.exists():
        page_map = json.loads(toc_pages_path.read_text(encoding="utf-8"))

    md_text = BODY.read_text(encoding="utf-8")
    # markdown deliverable: add a title block and TOC (no page numbers)
    md_out = ["# 四人联机共斗 ARPG 求职 Demo 需求方案", "", "> 版本 v0.4（基线确认版） · 2026-12-23 · 战斗切片 · 个人求职作品", "",
              "> 本文档只借鉴第三人称动作、英雄技能与多人共斗的品类结构，不复刻任何第三方 IP、角色、名称、美术、界面或关卡。", ""]
    md_out.append(md_text)
    (DOCS / f"{BASE}.md").write_text("\n".join(md_out), encoding="utf-8")

    doc = Document()
    # page setup
    section = doc.sections[0]
    section.page_width = Cm(21.0)
    section.page_height = Cm(29.7)
    section.top_margin = Cm(2.2)
    section.bottom_margin = Cm(2.0)
    section.left_margin = Cm(2.0)
    section.right_margin = Cm(2.0)
    section.header_distance = Cm(1.1)
    section.footer_distance = Cm(1.0)

    build_styles(doc)
    core = doc.core_properties
    core.title = "四人联机共斗 ARPG 求职 Demo 需求方案"
    core.subject = "求职 Demo 需求基线（v0.4，已确认）"
    core.author = "个人求职作品"
    core.keywords = "ARPG, 本地联机, 战斗, 装备, 需求方案, 求职Demo"
    core.comments = "基于 UE 5.9 项目现状和 2026-12-23 基线确认更新"

    add_headers_footers(doc)
    build_cover(doc)

    # paragraphs are rendered after the TOC, so collect chapter titles first
    chapters = [
        line[3:].strip()
        for line in md_text.splitlines()
        if line.startswith("## ") and not line.startswith("### ")
    ]
    build_toc(doc, chapters, page_map)
    render_markdown(doc, md_text)
    add_footer_note(doc)

    out_docx = DOCS / f"{BASE}.docx"
    normalize_xml_order(doc)
    doc.save(out_docx)
    print(f"Wrote {out_docx}")
    print(f"Wrote {DOCS / (BASE + '.md')}")
    print(f"Chapters: {len(chapters)}")
    if not page_map:
        print("No TOC page map supplied; TOC page numbers show as dashes.")


if __name__ == "__main__":
    main()

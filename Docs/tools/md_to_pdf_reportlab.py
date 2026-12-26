# -*- coding: utf-8 -*-
"""Fallback renderer: builds the spec PDF from the markdown with reportlab.

LibreOffice headless conversion could not store output in this environment, so
the v0.2 PDF is rendered directly from the same markdown source (reportlab +
SimHei embedding) to keep the PDF in sync with the markdown/docx content.
"""
import re
import sys
from pathlib import Path

from reportlab.lib import colors
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.units import cm
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus import (
    Image, KeepTogether, Paragraph, SimpleDocTemplate, Spacer, Table, TableStyle,
)

FONT_PATH = r"C:\Windows\Fonts\simhei.ttf"
pdfmetrics.registerFont(TTFont("SimHei", FONT_PATH))
pdfmetrics.registerFontFamily(
    "SimHei", normal="SimHei", bold="SimHei", italic="SimHei", boldItalic="SimHei"
)

PAGE_W, PAGE_H = A4
MARGIN = 2.4 * cm
CONTENT_W = PAGE_W - 2 * MARGIN

STYLE_TITLE = ParagraphStyle("TitleCJK", fontName="SimHei", fontSize=25, leading=34,
                             spaceAfter=10, wordWrap="CJK", textColor=colors.HexColor("#1F2937"))
STYLE_H2 = ParagraphStyle("H2CJK", fontName="SimHei", fontSize=18.5, leading=26,
                          spaceBefore=14, spaceAfter=8, wordWrap="CJK",
                          textColor=colors.HexColor("#1F2937"))
STYLE_H3 = ParagraphStyle("H3CJK", fontName="SimHei", fontSize=15.5, leading=23,
                          spaceBefore=10, spaceAfter=5, wordWrap="CJK",
                          textColor=colors.HexColor("#374151"))
STYLE_QUOTE = ParagraphStyle("QuoteCJK", fontName="SimHei", fontSize=11.5, leading=18,
                             leftIndent=10, textColor=colors.HexColor("#4B5563"),
                             spaceAfter=4, wordWrap="CJK")
STYLE_BODY = ParagraphStyle("BodyCJK", fontName="SimHei", fontSize=12.2, leading=21.5,
                            spaceAfter=6, wordWrap="CJK", textColor=colors.black)
STYLE_BULLET = ParagraphStyle("BulletCJK", parent=STYLE_BODY, leftIndent=16,
                              bulletIndent=2, spaceAfter=3)
STYLE_TABLE = ParagraphStyle("TableCJK", fontName="SimHei", fontSize=10.6, leading=15.6,
                             wordWrap="CJK")
STYLE_TABLE_HEAD = ParagraphStyle("TableHeadCJK", parent=STYLE_TABLE,
                                  textColor=colors.HexColor("#111827"))
STYLE_CAPTION = ParagraphStyle("CaptionCJK", fontName="SimHei", fontSize=8.5, leading=12,
                               alignment=1, textColor=colors.HexColor("#6B7280"),
                               spaceBefore=2, spaceAfter=8, wordWrap="CJK")
STYLE_CODE = ParagraphStyle("CodeCJK", fontName="SimHei", fontSize=8.6, leading=13,
                            leftIndent=10, rightIndent=6,
                            backColor=colors.HexColor("#F5F7FA"),
                            borderColor=colors.HexColor("#F26B21"), borderWidth=0.8,
                            borderPadding=4, spaceBefore=4, spaceAfter=7, wordWrap="CJK")


def inline(text: str) -> str:
    text = text.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
    text = re.sub(r"\*\*(.+?)\*\*", r"<b>\1</b>", text)
    text = text.replace("`", "")
    return text


TABLE_WIDTH_WEIGHTS = {
    ("对象", "数量", "S2 形态", "通过标准"): [13, 8, 42, 37],
    ("编号", "表（文件名）", "关键字段", "S2 行与初始值"): [8, 15, 37, 40],
    ("文件", "路径（相对项目 Saved 目录）", "说明"): [10, 38, 52],
    ("分区", "位置", "显示内容", "S2 约定"): [8, 12, 38, 42],
    ("编号", "操作", "通过标准"): [10, 32, 58],
    ("对象", "数量", "S3 形态", "通过标准"): [16, 8, 38, 38],
    ("分区", "位置", "显示内容", "S3 约定"): [10, 10, 36, 44],
    ("字段", "含义", "默认值（阿木/小满/小禾）"): [22, 38, 40],
}


def make_table(rows, base_dir: Path):
    ncols = max(len(r) for r in rows)
    rows = [r + [""] * (ncols - len(r)) for r in rows]
    header, body = rows[0], rows[1:]

    def clean(cell: str):
        return re.sub(r"[`*]", "", cell).strip()

    preset = TABLE_WIDTH_WEIGHTS.get(tuple(clean(h) for h in header))
    if preset and len(preset) == ncols:
        total = sum(preset)
        widths = [CONTENT_W * w / total for w in preset]
    else:
        weights = []
        for c in range(ncols):
            longest = max(len(re.sub(r"[`*]", "", r[c])) for r in rows)
            avg = sum(len(re.sub(r"[`*]", "", r[c])) for r in rows) / max(1, len(rows))
            weights.append(max(4.0, (longest * 0.55 + avg * 0.45)))
        total = sum(weights)
        min_w = 1.15 * cm
        widths = [max(min_w, CONTENT_W * w / total) for w in weights]
        scale = CONTENT_W / sum(widths)
        widths = [w * scale for w in widths]

    data = [[Paragraph(inline(c), STYLE_TABLE_HEAD) for c in header]]
    for r in body:
        data.append([Paragraph(inline(c), STYLE_TABLE) for c in r])

    table = Table(data, colWidths=widths, repeatRows=1, hAlign="LEFT")
    table.setStyle(TableStyle([
        ("GRID", (0, 0), (-1, -1), 0.5, colors.HexColor("#9CA3AF")),
        ("BACKGROUND", (0, 0), (-1, 0), colors.HexColor("#E5E7EB")),
        ("VALIGN", (0, 0), (-1, -1), "TOP"),
        ("LEFTPADDING", (0, 0), (-1, -1), 4),
        ("RIGHTPADDING", (0, 0), (-1, -1), 4),
        ("TOPPADDING", (0, 0), (-1, -1), 3),
        ("BOTTOMPADDING", (0, 0), (-1, -1), 3),
    ]))
    return table


def build(md_path: Path, pdf_path: Path):
    lines = md_path.read_text(encoding="utf-8").splitlines()
    base_dir = md_path.parent
    story = []
    i = 0
    while i < len(lines):
        line = lines[i]
        stripped = line.strip()
        if not stripped:
            i += 1
            continue

        if stripped.startswith("```"):
            code_lines = []
            i += 1
            while i < len(lines) and not lines[i].strip().startswith("```"):
                code_lines.append(lines[i])
                i += 1
            i += 1
            code_text = "<br/>".join(
                c.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
                for c in code_lines
            )
            story.append(Paragraph(code_text, STYLE_CODE))
            continue

        if stripped.startswith("|") and i + 1 < len(lines) and re.match(r"^\s*\|[\s\-:|]+\|\s*$", lines[i + 1]):
            rows = []
            while i < len(lines) and lines[i].strip().startswith("|"):
                cells = [c.strip() for c in lines[i].strip().strip("|").split("|")]
                if not re.match(r"^[\s\-:|]+$", lines[i].strip().strip("|")):
                    rows.append(cells)
                i += 1
            story.append(Spacer(1, 3))
            story.append(make_table(rows, base_dir))
            story.append(Spacer(1, 7))
            continue

        m = re.match(r"^!\[(.*?)\]\((.*?)\)\s*$", stripped)
        if m:
            alt, rel = m.group(1), m.group(2)
            img_path = (base_dir / rel).resolve()
            from PIL import Image as PILImage
            with PILImage.open(img_path) as im:
                w, h = im.size
            draw_w = min(CONTENT_W, 17 * cm)
            draw_h = draw_w * h / w
            img = Image(str(img_path), width=draw_w, height=draw_h)
            img.hAlign = "CENTER"
            story.append(KeepTogether([img, Paragraph(inline(alt), STYLE_CAPTION)]))
            i += 1
            continue

        if stripped.startswith("### "):
            story.append(Paragraph(inline(stripped[4:]), STYLE_H3))
        elif stripped.startswith("## "):
            story.append(Paragraph(inline(stripped[3:]), STYLE_H2))
        elif stripped.startswith("# "):
            story.append(Paragraph(inline(stripped[2:]), STYLE_TITLE))
        elif stripped.startswith("> "):
            story.append(Paragraph(inline(stripped[2:]), STYLE_QUOTE))
        elif stripped.startswith("- "):
            story.append(Paragraph(inline(stripped[2:]), STYLE_BULLET, bulletText="•"))
        elif re.match(r"^\d+\.\s+", stripped):
            num = re.match(r"^(\d+)\.\s+", stripped).group(1)
            body = re.sub(r"^\d+\.\s+", "", stripped)
            story.append(Paragraph(inline(body), STYLE_BULLET, bulletText=f"{num}."))
        else:
            story.append(Paragraph(inline(stripped), STYLE_BODY))
        i += 1

    def footer(canvas, doc):
        canvas.saveState()
        canvas.setFont("SimHei", 8)
        canvas.setFillColor(colors.HexColor("#6B7280"))
        canvas.drawCentredString(PAGE_W / 2, 0.9 * cm, f"第 {doc.page} 页")
        canvas.setStrokeColor(colors.HexColor("#D1D5DB"))
        canvas.setLineWidth(0.4)
        canvas.line(MARGIN, 1.35 * cm, PAGE_W - MARGIN, 1.35 * cm)
        canvas.restoreState()

    doc_title = md_path.stem
    for ln in lines:
        if ln.startswith("# "):
            doc_title = ln[2:].strip()
            break
    doc = SimpleDocTemplate(
        str(pdf_path), pagesize=A4,
        leftMargin=MARGIN, rightMargin=MARGIN,
        topMargin=2.0 * cm, bottomMargin=2.0 * cm,
        title=doc_title, author="train",
    )
    doc.build(story, onFirstPage=footer, onLaterPages=footer)


if __name__ == "__main__":
    md = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parent.parent / "首个战斗切片_内容与界面规格_v0.2.md"
    out = Path(sys.argv[2]) if len(sys.argv) > 2 else md.with_suffix(".pdf")
    build(md, out)
    print(f"PDF written: {out} ({out.stat().st_size} bytes)")



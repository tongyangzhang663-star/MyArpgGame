# -*- coding: utf-8 -*-
from docx import Document
from docx.table import Table

path = r"F:\UE_5.9\tutorial\train\Docs\四人联机ARPG_需求方案_v0.1.docx"
doc = Document(path)
body = doc.element.body
for idx, child in enumerate(body.iterchildren()):
    tag = child.tag.split("}")[-1]
    if tag == "p":
        from docx.text.paragraph import Paragraph
        p = Paragraph(child, doc)
        text = p.text.strip()
        if any(k in text for k in ["7.4 完成定义", "构建号、变更记录", "未达标项不得", "8. 风险与应对"]):
            f = p.paragraph_format
            print(f"body[{idx}] P {text[:50]!r}")
            print("   style=", p.style.name, "pbb=", f.page_break_before,
                  "kwn=", f.keep_with_next, "kt=", f.keep_together,
                  "sa=", f.space_after, "ls=", f.line_spacing)
    elif tag == "tbl":
        t = Table(child, doc)
        print(f"body[{idx}] TABLE rows={len(t.rows)}")
print("last body children:")
for idx, child in list(enumerate(body.iterchildren()))[-8:]:
    print(idx, child.tag.split("}")[-1])

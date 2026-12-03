#!/usr/bin/env python3
"""Build a versioned PDF from docs/MANUAL.md and resolve its source links."""
import argparse
from html import escape
from io import BytesIO
from pathlib import Path
import re
from urllib.parse import quote, unquote

from markdown_it import MarkdownIt
from reportlab.lib import colors
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.utils import ImageReader
from reportlab.pdfgen import canvas
from reportlab.platypus import (
    Image, ListFlowable, ListItem, PageBreak, Paragraph, Preformatted,
    SimpleDocTemplate, Spacer,
)

ROOT = Path(__file__).resolve().parents[1]
GITHUB = "https://github.com/logik93/APflex"
PDF = ROOT / "docs" / "APflex-Manual.pdf"
MARKDOWN = MarkdownIt("commonmark", {"html": False})
WIDTH, HEIGHT = A4
MARGIN = 54
INK = colors.HexColor("#171B30")
MUTED = colors.HexColor("#45516A")
TEAL = colors.HexColor("#006A83")
CYAN = colors.HexColor("#47DAEC")
PALE = colors.HexColor("#D7E2EA")
DARK = colors.HexColor("#101426")
BODY = ParagraphStyle("Body", fontName="Helvetica", fontSize=11.2, leading=16.1,
                      textColor=INK, spaceAfter=8)
TITLE = ParagraphStyle("Title", parent=BODY, fontName="Helvetica-Bold",
                       fontSize=25, leading=30, spaceAfter=16)
HEADING = ParagraphStyle("Heading", parent=BODY, fontName="Helvetica-Bold",
                         fontSize=12, leading=16, textColor=TEAL,
                         spaceBefore=8, spaceAfter=5, keepWithNext=True)
ITEM = ParagraphStyle("Item", parent=BODY, spaceAfter=4)
CAPTION = ParagraphStyle("Caption", parent=BODY, fontSize=9.2, leading=12,
                         textColor=MUTED, spaceBefore=6)
CODE = ParagraphStyle("Code", parent=BODY, fontName="Courier", fontSize=9.2,
                      leading=13, backColor=colors.HexColor("#EDF3F7"),
                      borderPadding=8, spaceBefore=6, spaceAfter=12)


def source_location(href, base):
    path, separator, fragment = unquote(href.removeprefix("code:")).partition("#")
    source = (ROOT / path).resolve()
    if not separator or not fragment or not source.is_relative_to(ROOT):
        raise ValueError(f"Invalid source link {href}")
    lines = source.read_text(encoding="utf-8").splitlines()
    matches = [number for number, line in enumerate(lines, 1) if fragment in line]
    if len(matches) != 1:
        raise ValueError(f"Source link {href} has {len(matches)} matches")
    start = matches[0]
    end = min(start + 11, len(lines))
    return f"{base}/{quote(path)}#L{start}-L{end}"


def inline_markup(token, source_base):
    parts = []
    formats = {
        "strong_open": "<b>", "strong_close": "</b>",
        "em_open": "<i>", "em_close": "</i>",
        "link_close": "</u></link>", "softbreak": " ", "hardbreak": "<br/>",
    }
    for child in token.children:
        kind = child.type
        if kind == "text":
            parts.append(escape(child.content))
        elif kind == "code_inline":
            parts.append(f'<font name="Courier">{escape(child.content)}</font>')
        elif kind == "link_open":
            href = child.attrGet("href")
            if href.startswith("code:"):
                href = source_location(href, source_base)
            parts.append(f'<link href="{escape(href, quote=True)}" color="#006A83"><u>')
        else:
            parts.append(formats[kind])
    return "".join(parts)


class Manual(SimpleDocTemplate):
    sections = ()

    def afterFlowable(self, flowable):
        heading = getattr(flowable, "section_title", None)
        if heading:
            index, title = heading
            if self.page != index + 1:
                raise ValueError(f"{title} did not start on its own page")
            bookmark = f"section-{index}"
            self.canv.bookmarkPage(bookmark)
            self.canv.addOutlineEntry(title, bookmark)


def section_contents(tokens, source_base):
    """Render the block types used by the manual, with one authored section per page."""
    story = [Spacer(1, 1), PageBreak()]
    sections = []
    i = 0
    while i < len(tokens):
        token = tokens[i]
        kind = token.type
        if kind == "heading_open":
            heading = tokens[i + 1]
            if token.tag == "h2":
                index = len(sections) + 1
                sections.append(heading.content)
                paragraph = Paragraph(inline_markup(heading, source_base), TITLE)
                paragraph.section_title = (index, heading.content)
                story.append(paragraph)
            elif token.tag == "h3":
                story.append(Paragraph(inline_markup(heading, source_base), HEADING))
            elif token.tag != "h1":
                raise ValueError(f"Unsupported heading {token.tag}")
            i += 3
        elif kind == "paragraph_open":
            content = tokens[i + 1]
            if len(content.children) == 1 and content.children[0].type == "image":
                picture = content.children[0]
                path = (ROOT / "docs" / picture.attrGet("src")).resolve()
                if not path.is_relative_to(ROOT / "docs"):
                    raise ValueError(f"Image must be in docs: {path}")
                image_data = path.read_bytes()
                image_width, image_height = ImageReader(BytesIO(image_data)).getSize()
                width = WIDTH - 2 * MARGIN - 12
                story.append(Image(BytesIO(image_data), width, width * image_height / image_width))
                story.append(Paragraph(escape(picture.content), CAPTION))
            else:
                story.append(Paragraph(inline_markup(content, source_base), BODY))
            i += 3
        elif kind in ("bullet_list_open", "ordered_list_open"):
            items = []
            i += 1
            while tokens[i].type == "list_item_open":
                item = tokens[i + 2]
                if [part.type for part in tokens[i:i + 5]] != [
                    "list_item_open", "paragraph_open", "inline", "paragraph_close", "list_item_close"
                ]:
                    raise ValueError("Manual lists use one paragraph per item")
                items.append(ListItem(Paragraph(inline_markup(item, source_base), ITEM)))
                i += 5
            story.append(ListFlowable(items, bulletType="1" if kind == "ordered_list_open" else "bullet",
                                      leftIndent=21, bulletFontSize=8, bulletColor=TEAL, spaceAfter=8))
            i += 1
        elif kind == "fence":
            story.append(Preformatted(token.content.rstrip(), CODE))
            i += 1
        elif kind == "hr":
            story.append(PageBreak())
            i += 1
        else:
            raise ValueError(f"Unsupported manual block {kind}")
    return story, sections


def cover(c, doc, version, release):
    c.setFillColor(DARK)
    c.rect(0, 0, WIDTH, HEIGHT, fill=1, stroke=0)
    c.setFillColor(CYAN)
    c.rect(MARGIN, HEIGHT - 70, 42, 3, fill=1, stroke=0)
    c.setFont("Helvetica-Bold", 11)
    c.drawString(MARGIN, HEIGHT - 94, f"{version}   /   VST3 + CLAP")
    c.setFillColor(colors.white)
    c.setFont("Helvetica-Bold", 64)
    c.drawString(MARGIN - 3, HEIGHT - 187, "APflex")
    c.setFont("Helvetica", 26)
    c.drawString(MARGIN, HEIGHT - 228, "User & Engineering Manual")
    c.setFillColor(PALE)
    c.setFont("Helvetica", 11)
    c.drawString(MARGIN, HEIGHT - 261, "Rhythmic audio processing for Windows, Linux, and macOS")
    c.drawString(MARGIN, HEIGHT - 281, "Created by wavelogik")
    c.setStrokeColor(colors.HexColor("#415169"))
    c.line(MARGIN, HEIGHT - 319, WIDTH - MARGIN, HEIGHT - 319)
    c.setFillColor(CYAN)
    c.setFont("Helvetica-Bold", 10)
    c.drawString(MARGIN, HEIGHT - 354, "CONTENTS")
    for index, title in enumerate(doc.sections, 1):
        y = HEIGHT - 382 - (index - 1) * 29
        c.setFont("Helvetica", 11)
        c.setFillColor(colors.white)
        c.drawString(MARGIN, y, title)
        c.setFillColor(CYAN)
        c.drawRightString(WIDTH - MARGIN, y, str(index + 1))
        c.linkRect("", f"section-{index}", (MARGIN, y - 4, WIDTH - MARGIN, y + 13),
                   relative=0, thickness=0)
    c.setFillColor(PALE)
    c.setFont("Helvetica", 9)
    c.drawString(MARGIN, 55, "GitHub release and plug-in downloads")
    c.linkURL(release, (MARGIN, 51, MARGIN + 174, 66), relative=0, thickness=0)


def page_chrome(c, doc, version):
    c.setStrokeColor(PALE)
    c.line(MARGIN, HEIGHT - 47, WIDTH - MARGIN, HEIGHT - 47)
    c.line(MARGIN, 43, WIDTH - MARGIN, 43)
    c.setFillColor(MUTED)
    c.setFont("Helvetica-Bold", 9)
    c.drawString(MARGIN, HEIGHT - 36, "APflex  /  USER & ENGINEERING MANUAL")
    c.drawRightString(WIDTH - MARGIN, HEIGHT - 36, version)
    c.setFont("Helvetica", 9)
    c.drawString(MARGIN, 29, "wavelogik")
    c.drawRightString(WIDTH - MARGIN, 29, str(doc.page))


def generate():
    cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    version = "v" + re.search(r"project\(APflex VERSION ([0-9.]+)", cmake)[1]
    source_base = f"{GITHUB}/blob/{version}"
    release = f"{GITHUB}/releases/tag/{version}"
    markdown = (ROOT / "docs" / "MANUAL.md").read_text(encoding="utf-8")
    markdown = markdown.replace("{{version}}", version).replace("{{release}}", release)
    markdown = markdown.replace("{{source}}", source_base)
    story, sections = section_contents(MARKDOWN.parse(markdown), source_base)
    output = BytesIO()
    doc = Manual(output, pagesize=A4, leftMargin=MARGIN, rightMargin=MARGIN,
                 topMargin=68, bottomMargin=60, title=f"APflex {version} User & Engineering Manual",
                 author="wavelogik", subject="Operation, DSP, compatibility, and release engineering")
    doc.sections = sections

    def deterministic_canvas(*args, **kwargs):
        kwargs.update(invariant=1, pageCompression=0)
        return canvas.Canvas(*args, **kwargs)

    doc.build(story, onFirstPage=lambda c, d: cover(c, d, version, release),
              onLaterPages=lambda c, d: page_chrome(c, d, version), canvasmaker=deterministic_canvas)
    if doc.page != len(sections) + 1:
        raise ValueError("A manual section overflowed its page. Edit the section or add a page break.")
    return output.getvalue()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="Verify that the checked-in PDF is current")
    args = parser.parse_args()
    generated = generate()
    if args.check:
        if not PDF.is_file() or PDF.read_bytes() != generated:
            parser.exit(1, "The manual PDF is out of date. Run python scripts/build-manual.py and commit it.\n")
        print("APflex manual is current")
    else:
        PDF.write_bytes(generated)
        print(PDF.relative_to(ROOT))


if __name__ == "__main__":
    main()

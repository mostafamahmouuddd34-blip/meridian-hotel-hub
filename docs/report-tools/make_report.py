# Builds the project report PDF.  Usage: python make_report.py <shots folder> <output.pdf>
import os
import sys

from PIL import Image
from reportlab.lib import colors
from reportlab.lib.enums import TA_LEFT
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.units import mm
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus import (Image as RLImage, KeepTogether, ListFlowable, ListItem, NextPageTemplate,
                                PageBreak, PageTemplate, Paragraph, Spacer, Table, TableStyle, Frame,
                                BaseDocTemplate)
from reportlab.platypus.tableofcontents import TableOfContents

sys.path.insert(0, os.path.dirname(__file__))
import content as C  # noqa: E402

SHOTS, OUT = sys.argv[1], sys.argv[2]
TMP = os.path.join(os.path.dirname(OUT), "_report_images")
os.makedirs(TMP, exist_ok=True)

# ---- look: the app's own colours
NIGHT = colors.HexColor("#0F2236")
PANEL = colors.HexColor("#1C3350")
GROUND = colors.HexColor("#EEF2F6")
LINE = colors.HexColor("#D9E0E8")
MUTED = colors.HexColor("#4A5A6E")
BRASS = colors.HexColor("#9C6F12")
BRASS_LIGHT = colors.HexColor("#D9B45A")
GREEN = colors.HexColor("#0F7B55")
RED = colors.HexColor("#B3261E")
INK = colors.HexColor("#14202E")

pdfmetrics.registerFont(TTFont("Body", "C:/Windows/Fonts/calibri.ttf"))
pdfmetrics.registerFont(TTFont("Body-Bold", "C:/Windows/Fonts/calibrib.ttf"))
pdfmetrics.registerFont(TTFont("Body-Italic", "C:/Windows/Fonts/calibrii.ttf"))
pdfmetrics.registerFontFamily("Body", normal="Body", bold="Body-Bold", italic="Body-Italic", boldItalic="Body-Bold")

S = {
    "h1": ParagraphStyle("h1", fontName="Body-Bold", fontSize=22, leading=27, textColor=NIGHT, spaceBefore=4, spaceAfter=10),
    "h2": ParagraphStyle("h2", fontName="Body-Bold", fontSize=15, leading=19, textColor=NIGHT, spaceBefore=12, spaceAfter=5),
    "h3": ParagraphStyle("h3", fontName="Body-Bold", fontSize=11.5, leading=15, textColor=BRASS, spaceBefore=8, spaceAfter=3),
    "body": ParagraphStyle("body", fontName="Body", fontSize=10.5, leading=15, textColor=INK, spaceAfter=6, alignment=TA_LEFT),
    "small": ParagraphStyle("small", fontName="Body", fontSize=9, leading=12, textColor=MUTED),
    "cell": ParagraphStyle("cell", fontName="Body", fontSize=9.5, leading=12.5, textColor=INK),
    "cellb": ParagraphStyle("cellb", fontName="Body-Bold", fontSize=9.5, leading=12.5, textColor=INK),
    "cellh": ParagraphStyle("cellh", fontName="Body-Bold", fontSize=9.5, leading=12.5, textColor=colors.white),
    "caption": ParagraphStyle("caption", fontName="Body", fontSize=9.5, leading=13, textColor=INK),
    "role": ParagraphStyle("role", fontName="Body-Bold", fontSize=9.5, leading=12, textColor=BRASS),
    "toc1": ParagraphStyle("toc1", fontName="Body", fontSize=11, leading=15, textColor=INK, leftIndent=0),
    "toc2": ParagraphStyle("toc2", fontName="Body", fontSize=9.5, leading=12.5, textColor=MUTED, leftIndent=14),
}

PAGE_W, PAGE_H = A4
MARGIN = 20 * mm
CONTENT_W = PAGE_W - 2 * MARGIN


class Doc(BaseDocTemplate):
    def afterFlowable(self, f):
        if isinstance(f, Paragraph) and getattr(f, "toc_level", None) is not None:
            text = f.getPlainText()
            key = "h%d" % id(f)
            self.canv.bookmarkPage(key)
            self.notify("TOCEntry", (f.toc_level, text, self.page, key))
            self.canv.addOutlineEntry(text, key, level=f.toc_level, closed=False)


def cover(canv, doc):
    canv.saveState()
    canv.setFillColor(NIGHT)
    canv.rect(0, 0, PAGE_W, PAGE_H, fill=1, stroke=0)
    # simple card logo, like the app icon
    x, y = MARGIN, PAGE_H - 70 * mm
    canv.setFillColor(PANEL)
    canv.roundRect(x, y, 22 * mm, 22 * mm, 4 * mm, fill=1, stroke=0)
    canv.setStrokeColor(BRASS_LIGHT)
    canv.setLineWidth(2.2)
    canv.roundRect(x + 4 * mm, y + 6 * mm, 14 * mm, 10 * mm, 1.5 * mm, fill=0, stroke=1)
    canv.line(x + 4 * mm, y + 12.5 * mm, x + 18 * mm, y + 12.5 * mm)
    canv.setFillColor(BRASS_LIGHT)
    canv.circle(x + 15 * mm, y + 9 * mm, 1 * mm, fill=1, stroke=0)

    canv.setFillColor(BRASS_LIGHT)
    canv.setFont("Body-Bold", 12)
    canv.drawString(MARGIN, PAGE_H - 95 * mm, "PROJECT REPORT")
    canv.setFillColor(colors.white)
    canv.setFont("Body-Bold", 44)
    canv.drawString(MARGIN, PAGE_H - 115 * mm, C.APP)
    canv.setFont("Body", 17)
    canv.setFillColor(colors.HexColor("#DCE4EE"))
    canv.drawString(MARGIN, PAGE_H - 127 * mm, C.TAGLINE)

    lines = ["Windows desktop application", "C++17  ·  Qt 6 Widgets  ·  PostgreSQL",
             "Version %s  ·  December 2026" % C.VERSION]
    canv.setFont("Body", 12)
    canv.setFillColor(colors.HexColor("#B8C4D2"))
    for i, t in enumerate(lines):
        canv.drawString(MARGIN, 60 * mm - i * 7 * mm, t)
    canv.restoreState()


def normal_page(canv, doc):
    canv.saveState()
    canv.setFont("Body", 8.5)
    canv.setFillColor(MUTED)
    canv.drawString(MARGIN, 11 * mm, "%s  ·  Project report" % C.APP)
    canv.drawRightString(PAGE_W - MARGIN, 11 * mm, str(doc.page))
    canv.setStrokeColor(LINE)
    canv.setLineWidth(0.6)
    canv.line(MARGIN, 15 * mm, PAGE_W - MARGIN, 15 * mm)
    canv.restoreState()


def H(text, level):
    p = Paragraph(text, S["h1"] if level == 0 else S["h2"])
    p.toc_level = level
    return p


def P(text, style="body"):
    return Paragraph(text, S[style])


def bullets(items, style="body"):
    return ListFlowable([ListItem(P(t, style), leftIndent=12, value="circle") for t in items],
                        bulletType="bullet", start="•", leftIndent=12, bulletFontName="Body",
                        bulletColor=BRASS, bulletFontSize=10)


def table(rows, widths, header=True, zebra=True, bold_first=False):
    data = []
    for r, row in enumerate(rows):
        cells = []
        for c, v in enumerate(row):
            st = "cellh" if header and r == 0 else ("cellb" if bold_first and c == 0 else "cell")
            cells.append(Paragraph(str(v), S[st]))
        data.append(cells)
    t = Table(data, colWidths=widths, repeatRows=1 if header else 0)
    style = [
        ("VALIGN", (0, 0), (-1, -1), "TOP"),
        ("TOPPADDING", (0, 0), (-1, -1), 5),
        ("BOTTOMPADDING", (0, 0), (-1, -1), 5),
        ("LEFTPADDING", (0, 0), (-1, -1), 7),
        ("RIGHTPADDING", (0, 0), (-1, -1), 7),
        ("LINEBELOW", (0, 0), (-1, -1), 0.5, LINE),
    ]
    if header:
        style += [("BACKGROUND", (0, 0), (-1, 0), NIGHT)]
    if zebra:
        for r in range(1 if header else 0, len(rows)):
            if r % 2 == 0:
                style.append(("BACKGROUND", (0, r), (-1, r), GROUND))
    t.setStyle(TableStyle(style))
    return t


def shot(name, crop=None, max_h=150 * mm):
    """Screenshot with a thin frame, scaled to the text width."""
    src = os.path.join(SHOTS, name)
    im = Image.open(src).convert("RGB")
    if crop and im.height > crop:
        im = im.crop((0, 0, im.width, crop))
    framed = Image.new("RGB", (im.width + 4, im.height + 4), (217, 224, 232))
    framed.paste(im, (2, 2))
    out = os.path.join(TMP, name.replace(" ", "_"))
    framed.save(out, optimize=True)
    w = min(CONTENT_W, framed.width * 0.43)   # same zoom for every screenshot; small dialogs stay small and sharp
    h = w * framed.height / framed.width
    if h > max_h:
        h = max_h
        w = h * framed.width / framed.height
    img = RLImage(out, width=w, height=h)
    img.hAlign = "CENTER"
    return img


def caption(n, title, text):
    t = Table([[Paragraph("<b>Figure %d. %s</b><br/>%s" % (n, title, text), S["caption"])]], colWidths=[CONTENT_W])
    t.setStyle(TableStyle([
        ("BACKGROUND", (0, 0), (-1, -1), GROUND),
        ("LEFTPADDING", (0, 0), (-1, -1), 10), ("RIGHTPADDING", (0, 0), (-1, -1), 10),
        ("TOPPADDING", (0, 0), (-1, -1), 7), ("BOTTOMPADDING", (0, 0), (-1, -1), 8),
    ]))
    return t


def status_flow():
    cells, widths = [], []
    for i, s in enumerate(C.STATUS_FLOW):
        cells.append(Paragraph("<b>%s</b>" % s, ParagraphStyle("sf", parent=S["cell"], textColor=colors.white, alignment=1)))
        widths.append(28 * mm)
        if i < len(C.STATUS_FLOW) - 1:
            cells.append(Paragraph("→", ParagraphStyle("arr", parent=S["cell"], textColor=BRASS, fontSize=14, alignment=1)))
            widths.append(7 * mm)
    t = Table([cells], colWidths=widths)
    st = [("VALIGN", (0, 0), (-1, -1), "MIDDLE"), ("TOPPADDING", (0, 0), (-1, -1), 7), ("BOTTOMPADDING", (0, 0), (-1, -1), 7)]
    for i in range(0, len(cells), 2):
        st.append(("BACKGROUND", (i, 0), (i, 0), NIGHT if i < len(cells) - 1 else GREEN))
    t.setStyle(TableStyle(st))
    return t


# ---- story
doc = Doc(OUT, pagesize=A4, leftMargin=MARGIN, rightMargin=MARGIN, topMargin=MARGIN, bottomMargin=22 * mm,
          title="%s - Project report" % C.APP, author=C.APP, subject="Project report")
frame = Frame(MARGIN, 22 * mm, CONTENT_W, PAGE_H - MARGIN - 22 * mm, id="f", leftPadding=0, rightPadding=0, topPadding=0, bottomPadding=0)
doc.addPageTemplates([PageTemplate(id="cover", frames=[frame], onPage=cover),
                      PageTemplate(id="normal", frames=[frame], onPage=normal_page)])

story = [NextPageTemplate("normal"), PageBreak()]

toc = TableOfContents()
toc.levelStyles = [S["toc1"], S["toc2"]]
toc.dotsMinLevel = 0
story += [P("Contents", "h1"), Spacer(1, 4), toc, PageBreak()]

# 1 Introduction
story.append(H("1. Introduction and project overview", 0))
for t in C.INTRO:
    story.append(P(t))
story.append(H("1.1 The problem it solves", 1))
for t in C.PROBLEM:
    story.append(P(t))
story.append(H("1.2 Project objectives", 1))
story.append(bullets(C.OBJECTIVES))

# 2 Features
story.append(H("2. Main features", 0))
story.append(P("The table lists every main feature of the application. Each one is explained in more detail with its page in section 5."))
story.append(table([["Feature", "What it does"]] + [[a, b] for a, b in C.FEATURES], [48 * mm, CONTENT_W - 48 * mm], bold_first=True))

# 3 Roles
story.append(PageBreak())
story.append(H("3. Users, roles and permissions", 0))
story.append(P("There are three roles. A person's role decides which pages appear in their sidebar and which data they "
               "can read or change. The same rules are enforced in the application and in the database."))
t = table(C.ROLES_TABLE, [CONTENT_W - 3 * 30 * mm, 30 * mm, 30 * mm, 30 * mm], bold_first=True)
story.append(t)
story.append(H("3.1 Data rules", 1))
story.append(bullets(C.DATA_RULES))
story.append(P("Sample staff in the system: Operations: Nour Adel, Karim Fathy. Sales: Salma Hassan, Youssef Samir, "
               "Mariam Ali. Manager: Mustafa.", "small"))

# 4 Workflow
story.append(H("4. Workflow", 0))
story.append(P("An event moves through the teams in six steps. Each step appears in the next team's to-do list, so "
               "nobody has to send emails to pass the work on."))
wf = [["Step", "Who", "What happens"]]
for i, (who, what, detail) in enumerate(C.WORKFLOW, 1):
    wf.append(["<b>%d. %s</b>" % (i, what), who, detail])
story.append(table(wf, [42 * mm, 24 * mm, CONTENT_W - 66 * mm]))
story.append(H("4.1 Event status", 1))
story.append(P("The event's status changes automatically at each step. An event can also be cancelled by the Manager at any time; "
               "hotels not yet booked are then cancelled too."))
story.append(status_flow())
story.append(Spacer(1, 6))
story.append(P("If Operations cannot book a hotel, it is marked <i>not available</i>. Sales then gets a to-do item and offers "
               "another submitted hotel from the Confirm deal page, and Operations is asked to book the new one."))

# 5 Pages
story.append(PageBreak())
story.append(H("5. Pages and screens", 0))
story.append(P("This section explains every window and page of the application, in the order a user meets them. For each "
               "one: who can open it, its purpose, a screenshot with its explanation directly below, its components, and "
               "how it works. The screenshots were taken from the application with the company's sample data."))
fig = 0
for i, pg in enumerate(C.PAGES, 1):
    fig += 1
    if i > 1:
        story.append(PageBreak())
    story.append(H("5.%d %s" % (i, pg["title"]), 1))
    story.append(P("Who can open it: %s" % pg["role"], "role"))
    story.append(Spacer(1, 4))
    story.append(KeepTogether([shot(pg["image"], pg.get("crop"), max_h=112 * mm), Spacer(1, 3),
                               caption(fig, pg["title"], pg["purpose"])]))
    story.append(P("Components", "h3"))
    story.append(bullets(pg["components"]))
    story.append(P("How it works", "h3"))
    story.append(bullets(pg["how"]))

# 6 Interactions
story.append(PageBreak())
story.append(H("6. How the pages work together", 0))
story.append(P("The pages are connected by the data they share and by buttons that jump to the next page with the right "
               "event already selected."))
links = [
    ["From", "Action", "Result"],
    ["Send event to Operations", "Manager sends an event", "New item in the Operations to-do list; event card on the Operations dashboard"],
    ["Operations dashboard", "Click a to-do item or Add or edit options", "Opens Add hotel options or Record GTBeds booking with that event selected"],
    ["Add hotel options", "Submit options to Sales", "Event appears on the Sales dashboard and in the Sales to-do list; the Quotation builder can use the options"],
    ["Sales dashboard", "Build quotation / Confirm deal", "Opens the Quotation builder or Confirm deal with that event selected"],
    ["Quotation builder", "Mark as sent to client", "Event becomes Quoted and is listed on Confirm deal; a follow-up item is added to the Sales to-do list"],
    ["Confirm deal", "Confirm deal", "Client invoice appears in Finance; each hotel appears in Record GTBeds booking and the Operations to-do list"],
    ["Record GTBeds booking", "Record booking above the quoted net", "Cost above quote alerts in Record GTBeds booking and in Finance; lower profit"],
    ["Record GTBeds booking", "Not available in GTBeds", "Sales to-do item and an Offer alternative card on Confirm deal"],
    ["Finance", "Record a payment", "Amounts owed by clients or to GTBeds are reduced; listed in Payments"],
    ["Access and roles", "Add staff, change role, switch off", "Changes which pages the person sees at next sign-in; staff appear in Send event and Team performance"],
    ["Every page", "Any saved action", "A line in the activity log, shown in Latest activity and used by Team performance"],
]
story.append(table(links, [38 * mm, 45 * mm, CONTENT_W - 83 * mm], bold_first=True))

# 7 Technologies
story.append(PageBreak())
story.append(H("7. Technologies, tools and database", 0))
story.append(H("7.1 Technologies and tools", 1))
story.append(table([["Area", "Used in this project"]] + [[a, b] for a, b in C.TECH], [38 * mm, CONTENT_W - 38 * mm], bold_first=True))
story.append(H("7.2 Architecture", 1))
story.append(P("The code follows Clean Architecture in four layers. Each layer only depends on the layers above it in this list, "
               "so business rules do not depend on screens or on the database."))
story.append(table([["Layer", "Responsibility"]] + [[a, b] for a, b in C.ARCH], [32 * mm, CONTENT_W - 32 * mm], bold_first=True))
story.append(H("7.3 Database", 1))
story.append(P("All data is kept in one PostgreSQL database called <i>meridian</i>, in the schema <i>app</i>. It has 11 tables:"))
story.append(table([["Table", "What it stores"]] + [[a, b] for a, b in C.DB_TABLES], [36 * mm, CONTENT_W - 36 * mm], bold_first=True))
story.append(H("7.4 Security", 1))
story.append(bullets(C.SECURITY))

# 8 Testing and deployment
story.append(H("8. Testing and deployment", 0))
story.append(bullets([
    "<b>Unit tests (17)</b> check pricing, totals with different nights per hotel, margins, permissions and the score.",
    "<b>Database security tests (12)</b> sign in as each role, check that PostgreSQL blocks forbidden reads and writes, "
    "and run the whole workflow from event to booking.",
    "<b>User interface tests (10)</b> open every page as every role, check that other roles' pages are refused, and "
    "test the hotel form, the edit-deal window, account creation and the office server setting.",
    "<b>Packaging</b>: a script builds the release version, collects the Qt and PostgreSQL files with windeployqt, "
    "installs it into its own folder, puts a Sobih Operation icon on the desktop, and makes two zip files.",
    "<b>Office computers</b>: the office zip contains server.ini with the main computer's network address and "
    "<i>Add desktop icon.cmd</i>. The database runs on the main computer as an automatic Windows service.",
]))

# 9 Conclusion
story.append(H("9. Conclusion", 0))
for t in C.CONCLUSION:
    story.append(P(t))
story.append(H("9.1 Possible next steps", 1))
story.append(bullets(C.FUTURE))

doc.multiBuild(story)
print("Report written:", OUT)

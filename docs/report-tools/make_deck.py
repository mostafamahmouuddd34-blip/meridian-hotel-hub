# Builds the presentation.  Usage: python make_deck.py <shots folder> <output.pptx>
import os
import sys

from PIL import Image
from pptx import Presentation
from pptx.dml.color import RGBColor
from pptx.enum.shapes import MSO_SHAPE
from pptx.enum.text import MSO_ANCHOR, PP_ALIGN
from pptx.util import Inches, Pt, Emu

sys.path.insert(0, os.path.dirname(__file__))
import content as C  # noqa: E402

SHOTS, OUT = sys.argv[1], sys.argv[2]
TMP = os.path.join(os.path.dirname(OUT), "_deck_images")
os.makedirs(TMP, exist_ok=True)

NIGHT = RGBColor(0x0F, 0x22, 0x36)
PANEL = RGBColor(0x1C, 0x33, 0x50)
GROUND = RGBColor(0xEE, 0xF2, 0xF6)
LINE = RGBColor(0xD9, 0xE0, 0xE8)
MUTED = RGBColor(0x4A, 0x5A, 0x6E)
BRASS = RGBColor(0x9C, 0x6F, 0x12)
BRASS_L = RGBColor(0xD9, 0xB4, 0x5A)
GREEN = RGBColor(0x0F, 0x7B, 0x55)
CORAL = RGBColor(0xD6, 0x45, 0x3D)
INK = RGBColor(0x14, 0x20, 0x2E)
WHITE = RGBColor(0xFF, 0xFF, 0xFF)
SOFT = RGBColor(0xDC, 0xE4, 0xEE)
FONT = "Calibri"

prs = Presentation()
prs.slide_width, prs.slide_height = Inches(13.333), Inches(7.5)
BLANK = prs.slide_layouts[6]
SW, SH = 13.333, 7.5

# Short points for each screen slide (the full explanation goes in the speaker notes)
POINTS = {
    "signin": ["Personal sign-in name and password", "The database itself checks the password",
               "Forgot password and Create account links", "Office computers find the server from server.ini"],
    "create": ["New person fills in name, role and password", "A Manager approves with their own sign-in",
               "Refused if the approver is not a Manager"],
    "forgot": ["Choose a new password (8+ characters)", "A Manager must approve the change",
               "Nobody can take over an account alone"],
    "main": ["Sidebar shows only this role's pages", "Manager sees all pages, grouped by team",
             "Signed in as box with Sign out", "Brass GTBeds tags mark GTBeds data"],
    "noaccess": ["Account signed in, but has no role", "No pages are listed",
                 "Manager fixes it on Access and roles"],
    "send": ["Manager only", "Client, venue, dates, rooms, stars, budget, distance",
             "Goes straight to the Operations to-do list", "Events sent table; cancel with a reason"],
    "opsdash": ["Workflow strip shows where Operations acts", "Automatic to-do: new events, drafts, bookings, rate rechecks",
                "Hotel options by event, with state labels", "Submit drafts to Sales from each card"],
    "addopt": ["Type each hotel found in GTBeds", "Net rate, rooms, validity, GTBeds reference, cancellation",
               "Drafts can be edited or removed", "Submit to Sales locks the options"],
    "booking": ["Hotels from confirmed deals", "Record references, booked net, deadlines, guests",
                "Alert if booked above the quoted net", "Or mark Not available in GTBeds"],
    "salesdash": ["Sales to-do: quote, follow up, offer alternatives", "Only events with submitted options",
                  "Net rates of submitted options only", "Booking progress of confirmed deals"],
    "quote": ["Include hotels, set rooms and markup", "Client rate = net x (1 + markup %)",
              "Live totals, profit and margin", "Client proposal without net rates; copy or PDF"],
    "confirm": ["Confirm when the client accepts", "Invoice to the Manager, bookings to Operations",
                "Offer an alternative if a hotel is unavailable", "Booking progress of every deal"],
    "editdeal": ["Client takes only some hotels or days", "Own rooms and dates per hotel",
                 "Dates must stay within the event", "Totals recalculated live"],
    "finance": ["Clients owe us and we owe GTBeds", "Profit and margin per event",
                "Cost above quote and overdue alerts", "Record payments in and out"],
    "team": ["Card and score out of 100 per person", "Key numbers for Operations and Sales",
             "Today's activity, pending and overdue", "Completed tasks over the last 7 days"],
    "access": ["Staff list with role and access", "Change role, switch off, reset password, delete",
               "Add a staff member with a first password", "Cannot change or delete your own account"],
}


def rect(slide, x, y, w, h, fill, shape=MSO_SHAPE.RECTANGLE, line=None, name=None):
    s = slide.shapes.add_shape(shape, Inches(x), Inches(y), Inches(w), Inches(h))
    s.fill.solid()
    s.fill.fore_color.rgb = fill
    if line is None:
        s.line.fill.background()
    else:
        s.line.color.rgb = line
        s.line.width = Pt(1)
    s.shadow.inherit = False
    if shape == MSO_SHAPE.ROUNDED_RECTANGLE:
        s.adjustments[0] = 0.08
    if name:
        s.name = name
    return s


def text(slide, x, y, w, h, runs, size=16, color=INK, bold=False, align=PP_ALIGN.LEFT, anchor=MSO_ANCHOR.TOP,
         spacing_after=0, name=None):
    """runs: a string, or a list of paragraphs; each paragraph a string or (string, dict)."""
    tb = slide.shapes.add_textbox(Inches(x), Inches(y), Inches(w), Inches(h))
    if name:
        tb.name = name
    tf = tb.text_frame
    tf.word_wrap = True
    tf.margin_left = tf.margin_right = Inches(0)
    tf.margin_top = tf.margin_bottom = Inches(0)
    tf.vertical_anchor = anchor
    paras = runs if isinstance(runs, list) else [runs]
    for i, p in enumerate(paras):
        t, o = (p, {}) if isinstance(p, str) else p
        para = tf.paragraphs[0] if i == 0 else tf.add_paragraph()
        para.alignment = o.get("align", align)
        para.space_after = Pt(o.get("after", spacing_after))
        r = para.add_run()
        r.text = t
        f = r.font
        f.name = FONT
        f.size = Pt(o.get("size", size))
        f.bold = o.get("bold", bold)
        f.italic = o.get("italic", False)
        f.color.rgb = o.get("color", color)
    return tb


def bullets(slide, x, y, w, h, items, size=16, color=INK, dot=BRASS, gap=10):
    """Bullets drawn as small brass squares, so they look the same everywhere."""
    tb = slide.shapes.add_textbox(Inches(x), Inches(y), Inches(w), Inches(h))
    tf = tb.text_frame
    tf.word_wrap = True
    tf.margin_left = tf.margin_right = tf.margin_top = tf.margin_bottom = Inches(0)
    for i, t in enumerate(items):
        para = tf.paragraphs[0] if i == 0 else tf.add_paragraph()
        para.space_after = Pt(gap)
        r1 = para.add_run()
        r1.text = "■  "
        r1.font.name = FONT
        r1.font.size = Pt(size - 6)
        r1.font.color.rgb = dot
        r2 = para.add_run()
        r2.text = t
        r2.font.name = FONT
        r2.font.size = Pt(size)
        r2.font.color.rgb = color
    return tb


def title(slide, t, sub=None, dark=False):
    text(slide, 0.6, 0.45, 12.1, 0.8, t, size=34, bold=True, color=WHITE if dark else NIGHT, name="Title")
    if sub:
        text(slide, 0.6, 1.2, 12.1, 0.5, sub, size=16, color=SOFT if dark else MUTED, name="Subtitle")


def footer(slide, n, dark=False):
    text(slide, 0.6, 7.05, 6, 0.3, C.APP, size=11, color=SOFT if dark else MUTED)
    text(slide, 11.73, 7.05, 1.0, 0.3, str(n), size=11, color=SOFT if dark else MUTED, align=PP_ALIGN.RIGHT)


def background(slide, color):
    bg = slide.background.fill
    bg.solid()
    bg.fore_color.rgb = color


def logo(slide, x, y, s=0.9):
    rect(slide, x, y, s, s, PANEL, MSO_SHAPE.ROUNDED_RECTANGLE)
    card = rect(slide, x + s * 0.18, y + s * 0.28, s * 0.64, s * 0.44, PANEL, MSO_SHAPE.ROUNDED_RECTANGLE, line=BRASS_L)
    card.line.width = Pt(2)
    ln = slide.shapes.add_connector(1, Inches(x + s * 0.18), Inches(y + s * 0.43), Inches(x + s * 0.82), Inches(y + s * 0.43))
    ln.line.color.rgb = BRASS_L
    ln.line.width = Pt(2)
    dot = rect(slide, x + s * 0.62, y + s * 0.53, s * 0.08, s * 0.08, BRASS_L, MSO_SHAPE.OVAL)


def picture(slide, name, x, y, max_w, max_h, crop_ratio=None):
    im = Image.open(os.path.join(SHOTS, name)).convert("RGB")
    if crop_ratio:  # keep the top part so the picture fits the box shape
        want_h = int(im.width * crop_ratio)
        if im.height > want_h:
            im = im.crop((0, 0, im.width, want_h))
    out = os.path.join(TMP, name.replace(" ", "_"))
    im.save(out, optimize=True)
    ratio = im.width / im.height
    w = max_w
    h = w / ratio
    if h > max_h:
        h = max_h
        w = h * ratio
    px = x + (max_w - w) / 2
    py = y + (max_h - h) / 2
    # soft frame behind the screenshot
    frame = rect(slide, px - 0.06, py - 0.06, w + 0.12, h + 0.12, LINE, MSO_SHAPE.RECTANGLE)
    pic = slide.shapes.add_picture(out, Inches(px), Inches(py), Inches(w), Inches(h))
    pic.name = "Screenshot " + name
    return pic


def chip(slide, x, y, t, fill=WHITE, color=BRASS, w=None):
    w = w or (0.45 + 0.105 * len(t))
    c = rect(slide, x, y, w, 0.38, fill, MSO_SHAPE.ROUNDED_RECTANGLE)
    c.adjustments[0] = 0.5
    tf = c.text_frame
    tf.word_wrap = False
    tf.margin_left = tf.margin_right = Inches(0.1)
    tf.margin_top = tf.margin_bottom = Inches(0)
    tf.vertical_anchor = MSO_ANCHOR.MIDDLE
    p = tf.paragraphs[0]
    p.alignment = PP_ALIGN.CENTER
    r = p.add_run()
    r.text = t
    r.font.name = FONT
    r.font.size = Pt(13)
    r.font.bold = True
    r.font.color.rgb = color
    return c


n = 0


def new(dark=False):
    global n
    n += 1
    s = prs.slides.add_slide(BLANK)
    background(s, NIGHT if dark else GROUND)
    return s


def notes(slide, t):
    slide.notes_slide.notes_text_frame.text = t


# 1 Title -----------------------------------------------------------------------------------
s = new(dark=True)
logo(s, 0.8, 1.2, 1.1)
text(s, 0.8, 2.75, 10, 0.4, "PROJECT PRESENTATION", size=16, bold=True, color=BRASS_L)
text(s, 0.8, 3.15, 11.5, 1.2, C.APP, size=60, bold=True, color=WHITE)
text(s, 0.8, 4.35, 11, 0.6, C.TAGLINE, size=24, color=SOFT)
text(s, 0.8, 6.2, 11, 0.4, "Windows desktop application  ·  C++17  ·  Qt 6 Widgets  ·  PostgreSQL", size=16, color=SOFT)
notes(s, "Introduce the project: Sobih Operation is a Windows desktop application for a company that provides hotel "
         "accommodation to event organisers. Staff use it to pass each event from the Manager to Operations to Sales and back, "
         "and to keep track of quotes, bookings and money. Real hotel searches and reservations happen in GTBeds B2B.")

# 2 Overview --------------------------------------------------------------------------------
s = new()
title(s, "Project overview", "One internal system for event accommodation work")
cards = [
    ("The business", "Provides hotel rooms for event organisers, exhibition companies, conference organisers and summit agencies."),
    ("GTBeds B2B", "Hotel searches, availability, prices and real reservations happen in GTBeds, outside this app."),
    ("Sobih Operation", "Where staff record what they find and do in GTBeds, quote the client and track the money."),
]
for i, (h, b) in enumerate(cards):
    x = 0.6 + i * 4.1
    rect(s, x, 2.0, 3.8, 3.0, WHITE if i < 2 else NIGHT, MSO_SHAPE.ROUNDED_RECTANGLE)
    text(s, x + 0.35, 2.35, 3.1, 0.5, h, size=22, bold=True, color=BRASS if i < 2 else BRASS_L)
    text(s, x + 0.35, 3.0, 3.1, 1.9, b, size=16, color=INK if i < 2 else WHITE)
text(s, 0.6, 5.45, 12.1, 0.9, "The problem: events, hotel options, quotes and bookings were passed around in emails and "
     "spreadsheets. It was hard to see who had to act next, whether hotels were booked, and how much each event earned.",
     size=16, color=MUTED)
footer(s, n)
notes(s, " ".join(C.INTRO + C.PROBLEM))

# 3 Objectives ------------------------------------------------------------------------------
s = new()
title(s, "Objectives", "What the system was built to achieve")
objs = [("To-do lists", "Each team always knows what to do next"),
        ("One record", "Events, options, quotes, bookings and payments in one place"),
        ("Protected data", "Operations never sees prices; Sales never sees costs paid"),
        ("Automatic numbers", "Client rates, totals, profit and margin calculated for you"),
        ("Alerts", "Bookings above the quote and overdue payments stand out"),
        ("Team view", "The Manager sees how each person is performing")]
for i, (h, b) in enumerate(objs):
    col, row = i % 3, i // 3
    x, y = 0.6 + col * 4.1, 2.0 + row * 2.35
    rect(s, x, y, 3.8, 2.05, WHITE, MSO_SHAPE.ROUNDED_RECTANGLE)
    num = rect(s, x + 0.3, y + 0.3, 0.55, 0.55, NIGHT, MSO_SHAPE.OVAL)
    tf = num.text_frame
    tf.paragraphs[0].alignment = PP_ALIGN.CENTER
    r = tf.paragraphs[0].add_run()
    r.text = str(i + 1)
    r.font.name, r.font.size, r.font.bold, r.font.color.rgb = FONT, Pt(16), True, BRASS_L
    tf.vertical_anchor = MSO_ANCHOR.MIDDLE
    text(s, x + 1.05, y + 0.36, 2.6, 0.5, h, size=20, bold=True, color=NIGHT)
    text(s, x + 0.3, y + 1.05, 3.25, 0.9, b, size=15, color=MUTED)
footer(s, n)
notes(s, "Objectives: " + " ".join(C.OBJECTIVES))

# 4-5 Features -------------------------------------------------------------------------------
for part, (lo, hi) in enumerate([(0, 8), (8, 15)]):
    s = new()
    title(s, "Main features" + (" (continued)" if part else ""), "What the application can do")
    items = C.FEATURES[lo:hi]
    for i, (h, b) in enumerate(items):
        col, row = i % 2, i // 2
        x, y = 0.6 + col * 6.15, 1.9 + row * 1.24
        rect(s, x, y, 5.95, 1.12, WHITE, MSO_SHAPE.ROUNDED_RECTANGLE)
        rect(s, x + 0.25, y + 0.2, 0.16, 0.16, BRASS, MSO_SHAPE.RECTANGLE)
        text(s, x + 0.55, y + 0.1, 5.2, 0.4, h, size=17, bold=True, color=NIGHT)
        text(s, x + 0.55, y + 0.45, 5.25, 0.62, b, size=14, color=MUTED)
    footer(s, n)
    notes(s, " ".join("%s: %s" % fb for fb in items))

# 6 Roles ------------------------------------------------------------------------------------
s = new()
title(s, "Users, roles and permissions", "Each person signs in with their own account; the role decides what they see")
rows, cols = len(C.ROLES_TABLE), 4
tbl = s.shapes.add_table(rows, cols, Inches(0.6), Inches(1.95), Inches(8.2), Inches(4.7)).table
widths = [4.0, 1.4, 1.4, 1.4]
for c, w in enumerate(widths):
    tbl.columns[c].width = Inches(w)
for r, row in enumerate(C.ROLES_TABLE):
    for c, v in enumerate(row):
        cell = tbl.cell(r, c)
        cell.fill.solid()
        cell.fill.fore_color.rgb = NIGHT if r == 0 else (WHITE if r % 2 else GROUND)
        cell.margin_left = cell.margin_right = Inches(0.1)
        cell.vertical_anchor = MSO_ANCHOR.MIDDLE
        p = cell.text_frame.paragraphs[0]
        p.alignment = PP_ALIGN.LEFT if c == 0 else PP_ALIGN.CENTER
        run = p.add_run()
        run.text = v
        run.font.name, run.font.size = FONT, Pt(14)
        run.font.bold = r == 0 or (c > 0 and v == "Yes")
        run.font.color.rgb = WHITE if r == 0 else (GREEN if v == "Yes" else (MUTED if v == "No" else INK))
rect(s, 9.2, 1.95, 3.55, 4.7, NIGHT, MSO_SHAPE.ROUNDED_RECTANGLE)
text(s, 9.5, 2.2, 3.0, 0.4, "Data rules", size=20, bold=True, color=BRASS_L)
bullets(s, 9.5, 2.8, 3.0, 3.7, ["Operations never sees selling prices, markup or profit",
                                "Sales sees net rates of submitted options only",
                                "Sales sees an event only after Operations submits options"],
        size=15, color=WHITE, dot=BRASS_L, gap=14)
footer(s, n)
notes(s, "Three roles: Manager, Operations and Sales. The sidebar only lists the pages the role may open, and the database "
         "enforces the same rules. " + " ".join(C.DATA_RULES))

# 7 Workflow -----------------------------------------------------------------------------------
s = new()
title(s, "Workflow, step by step", "Each step lands in the next team's to-do list")
tone = {"Manager": BRASS, "Operations": NIGHT, "Sales": GREEN}
for i, (who, what, detail) in enumerate(C.WORKFLOW):
    x = 0.6 + i * 2.05
    rect(s, x, 2.0, 1.9, 4.6, WHITE, MSO_SHAPE.ROUNDED_RECTANGLE)
    circ = rect(s, x + 0.2, 2.25, 0.6, 0.6, tone[who], MSO_SHAPE.OVAL)
    tf = circ.text_frame
    tf.vertical_anchor = MSO_ANCHOR.MIDDLE
    p = tf.paragraphs[0]
    p.alignment = PP_ALIGN.CENTER
    r = p.add_run()
    r.text = str(i + 1)
    r.font.name, r.font.size, r.font.bold, r.font.color.rgb = FONT, Pt(18), True, WHITE
    text(s, x + 0.2, 3.0, 1.55, 0.35, who.upper(), size=12, bold=True, color=tone[who])
    text(s, x + 0.2, 3.35, 1.6, 0.9, what, size=17, bold=True, color=NIGHT)
    short = {
        0: "Client, dates, rooms, budget and limits",
        1: "Hotels from GTBeds with net rates, then submit",
        2: "Pick hotels, rooms and markup; send the proposal",
        3: "Client accepts; invoice and bookings are created",
        4: "Record references, booked net and deadlines",
        5: "Payments both ways, profit and alerts",
    }[i]
    text(s, x + 0.2, 4.35, 1.55, 2.1, short, size=14, color=MUTED)
footer(s, n)
notes(s, " ".join("Step %d, %s, %s: %s" % (i + 1, w, a, d) for i, (w, a, d) in enumerate(C.WORKFLOW)))

# 8 Status -------------------------------------------------------------------------------------
s = new()
title(s, "Event status", "The status changes by itself at each step")
for i, st in enumerate(C.STATUS_FLOW):
    x = 0.6 + i * 2.5
    box = rect(s, x, 2.6, 2.1, 1.3, GREEN if i == len(C.STATUS_FLOW) - 1 else NIGHT, MSO_SHAPE.ROUNDED_RECTANGLE)
    tf = box.text_frame
    tf.word_wrap = True
    tf.vertical_anchor = MSO_ANCHOR.MIDDLE
    tf.margin_left = tf.margin_right = Inches(0.1)
    p = tf.paragraphs[0]
    p.alignment = PP_ALIGN.CENTER
    r = p.add_run()
    r.text = st
    r.font.name, r.font.size, r.font.bold, r.font.color.rgb = FONT, Pt(17), True, WHITE
    if i < len(C.STATUS_FLOW) - 1:
        a = rect(s, x + 2.15, 3.1, 0.3, 0.3, BRASS, MSO_SHAPE.RIGHT_ARROW)
whos = ["Manager sends", "Operations submits", "Sales marks sent", "Sales confirms", "Operations books"]
for i, w in enumerate(whos):
    text(s, 0.6 + i * 2.5, 4.05, 2.1, 0.4, w, size=14, color=MUTED, align=PP_ALIGN.CENTER)
rect(s, 0.6, 5.0, 12.1, 1.4, WHITE, MSO_SHAPE.ROUNDED_RECTANGLE)
text(s, 0.95, 5.2, 11.5, 1.1, [("Cancelled", {"bold": True, "color": CORAL, "size": 17}),
                               ("The Manager can cancel an event at any time, with a reason. Hotels not yet booked are cancelled "
                                "too. If a hotel is not available in GTBeds, Sales offers another submitted hotel.", {"size": 15, "color": MUTED})])
footer(s, n)
notes(s, "Statuses in the database: sent, options_submitted, quoted, deal_confirmed, booked, and cancelled. The app shows them "
         "as: New, waiting for options; Options submitted; Quoted; Deal confirmed; Booked; Cancelled.")

# Section divider ---------------------------------------------------------------------------
s = new(dark=True)
text(s, 0.8, 2.6, 11, 0.5, "PART 2", size=16, bold=True, color=BRASS_L)
text(s, 0.8, 3.05, 11.5, 1.0, "The pages, one by one", size=48, bold=True, color=WHITE)
text(s, 0.8, 4.15, 11, 0.6, "Sign-in windows, then the Manager, Operations and Sales pages", size=20, color=SOFT)
footer(s, n, dark=True)
notes(s, "The next slides show every window and page of the app with a real screenshot. The speaker notes of each slide "
         "list all its parts and explain how it works.")

# Screen slides ------------------------------------------------------------------------------
for pg in C.PAGES:
    s = new()
    text(s, 0.6, 0.45, 12.1, 0.8, pg["title"], size=34, bold=True, color=NIGHT, name="Title")
    chip(s, 0.6, 1.25, pg["role"])
    pic_box = (0.6, 1.95, 7.9, 4.85)
    big = Image.open(os.path.join(SHOTS, pg["image"]))
    small_dialog = big.width < 700
    picture(s, pg["image"], *pic_box, crop_ratio=None if small_dialog else 4.85 / 7.9)
    rect(s, 8.85, 1.95, 3.9, 4.85, WHITE, MSO_SHAPE.ROUNDED_RECTANGLE)
    text(s, 9.15, 2.2, 3.35, 1.5, pg["purpose"], size=15, color=INK)
    bullets(s, 9.15, 3.7, 3.35, 3.0, POINTS[pg["key"]], size=14, color=MUTED, gap=8)
    footer(s, n)
    notes(s, pg["purpose"] + "\n\nWhat is on the screen:\n- " + "\n- ".join(pg["components"]) +
          "\n\nHow it works:\n- " + "\n- ".join(pg["how"]))

# How pages connect --------------------------------------------------------------------------
s = new()
title(s, "How the pages work together", "Buttons jump to the next page with the right event already selected")
flow = [("Send event", "Manager"), ("Operations dashboard", "Operations"), ("Add hotel options", "Operations"),
        ("Sales dashboard", "Sales"), ("Quotation builder", "Sales"), ("Confirm deal", "Sales"),
        ("Record GTBeds booking", "Operations"), ("Finance", "Manager")]
for i, (pname, who) in enumerate(flow):
    col, row = i % 4, i // 4
    x, y = 0.6 + col * 3.1, 2.0 + row * 1.75
    b = rect(s, x, y, 2.7, 1.2, tone[who], MSO_SHAPE.ROUNDED_RECTANGLE)
    text(s, x + 0.2, y + 0.18, 2.35, 0.3, who.upper(), size=12, bold=True, color=BRASS_L if who != "Manager" else WHITE)
    text(s, x + 0.2, y + 0.5, 2.35, 0.6, pname, size=17, bold=True, color=WHITE)
    if col < 3:
        rect(s, x + 2.75, y + 0.45, 0.3, 0.3, BRASS, MSO_SHAPE.RIGHT_ARROW)
rect(s, 0.6, 5.65, 12.1, 0.95, WHITE, MSO_SHAPE.ROUNDED_RECTANGLE)
text(s, 0.9, 5.82, 11.6, 0.7, "Every saved action also writes a line to the activity log, which feeds the Latest activity "
     "timelines and Team performance. Not available in GTBeds sends the hotel back to Sales as an alternative to offer.",
     size=15, color=MUTED)
footer(s, n)
notes(s, "Send event creates an Operations to-do item. Submitting options puts the event on the Sales dashboard. Mark as sent "
         "makes it Quoted and lists it on Confirm deal. Confirming creates the invoice in Finance and a booking task for each "
         "hotel in Record GTBeds booking. A booking above the quoted net creates alerts in the booking page and in Finance. "
         "Recording a payment updates what is owed. Access and roles changes which pages a person sees at next sign-in.")

# Technologies ---------------------------------------------------------------------------------
s = new()
title(s, "Technologies and tools", "Built as a native Windows desktop application")
for i, (a, b) in enumerate(C.TECH):
    col, row = i % 3, i // 3
    x, y = 0.6 + col * 4.1, 1.95 + row * 1.6
    rect(s, x, y, 3.8, 1.4, WHITE, MSO_SHAPE.ROUNDED_RECTANGLE)
    text(s, x + 0.3, y + 0.2, 3.3, 0.35, a.upper(), size=12, bold=True, color=BRASS)
    text(s, x + 0.3, y + 0.55, 3.3, 0.8, b, size=15, color=NIGHT)
footer(s, n)
notes(s, " ".join("%s: %s." % ab for ab in C.TECH))

# Architecture ---------------------------------------------------------------------------------
s = new()
title(s, "Architecture", "Clean Architecture in four layers")
layers = C.ARCH[::-1]  # ui on top
for i, (a, b) in enumerate(C.ARCH[::-1]):
    y = 1.95 + i * 1.18
    fill = [PANEL, NIGHT, NIGHT, BRASS][i] if False else [NIGHT, PANEL, RGBColor(0x2B, 0x47, 0x6B), BRASS][i]
    rect(s, 0.6, y, 2.6, 1.0, fill, MSO_SHAPE.ROUNDED_RECTANGLE)
    text(s, 0.6, y, 2.6, 1.0, a, size=20, bold=True, color=WHITE, align=PP_ALIGN.CENTER, anchor=MSO_ANCHOR.MIDDLE)
    rect(s, 3.4, y, 9.3, 1.0, WHITE, MSO_SHAPE.ROUNDED_RECTANGLE)
    text(s, 3.7, y + 0.12, 8.8, 0.8, b, size=14, color=INK, anchor=MSO_ANCHOR.MIDDLE)
footer(s, n)
notes(s, "Pages only call services; services check permissions and use repository interfaces; the data layer implements "
         "those interfaces with PostgreSQL; the domain holds the rules and has no database or screen code.")

# Database & security ------------------------------------------------------------------------
s = new()
title(s, "Database and security", "PostgreSQL holds all data; the database enforces the roles too")
rect(s, 0.6, 1.95, 5.6, 4.75, WHITE, MSO_SHAPE.ROUNDED_RECTANGLE)
text(s, 0.9, 2.15, 5.0, 0.4, "11 tables", size=20, bold=True, color=BRASS)
names = [t for t, _ in C.DB_TABLES]
for i, nm in enumerate(names):
    col, row = i % 2, i // 2
    text(s, 0.9 + col * 2.6, 2.75 + row * 0.62, 2.5, 0.4, nm, size=15, color=NIGHT, bold=True)
rect(s, 6.5, 1.95, 6.25, 4.75, NIGHT, MSO_SHAPE.ROUNDED_RECTANGLE)
text(s, 6.8, 2.15, 5.7, 0.4, "Security in the database", size=20, bold=True, color=BRASS_L)
bullets(s, 6.8, 2.75, 5.7, 3.8, ["One PostgreSQL login per employee",
                                 "Group roles: ops_team, sales_team, manager_team",
                                 "Table permissions (GRANTs) and Row Level Security",
                                 "26 SECURITY DEFINER functions check the caller",
                                 "Same checks repeated in the application layer",
                                 "Office network only (192.168.1.x), scram-sha-256"],
        size=15, color=WHITE, dot=BRASS_L, gap=9)
footer(s, n)
notes(s, "Tables: " + "; ".join("%s: %s" % t for t in C.DB_TABLES) + ". Security: " + " ".join(C.SECURITY))

# Testing ----------------------------------------------------------------------------------------
s = new()
title(s, "Testing and deployment", "Automated tests and a ready-to-share package")
stats = [("17", "unit tests", "Pricing, nights per hotel, margins, permissions, score"),
         ("12", "database security tests", "Each role is blocked from forbidden data; full workflow"),
         ("10", "user interface tests", "Every page for every role; forms and dialogs")]
for i, (num, lab, d) in enumerate(stats):
    x = 0.6 + i * 4.1
    rect(s, x, 1.95, 3.8, 2.55, WHITE, MSO_SHAPE.ROUNDED_RECTANGLE)
    text(s, x + 0.3, 2.1, 3.2, 1.0, num, size=54, bold=True, color=NIGHT)
    text(s, x + 0.3, 3.1, 3.2, 0.4, lab, size=17, bold=True, color=BRASS)
    text(s, x + 0.3, 3.55, 3.2, 0.9, d, size=14, color=MUTED)
rect(s, 0.6, 4.8, 12.1, 1.9, NIGHT, MSO_SHAPE.ROUNDED_RECTANGLE)
bullets(s, 0.95, 5.05, 11.5, 1.6, ["windeployqt package with a desktop icon; versioned install folder",
                                   "Office zip with server.ini: other computers use the same shared data",
                                   "Database runs as an automatic Windows service on the main computer"],
        size=15, color=WHITE, dot=BRASS_L, gap=8)
footer(s, n)
notes(s, "All three test suites pass. The package script builds the release, collects Qt and PostgreSQL files with "
         "windeployqt, installs it, creates the desktop icon and makes two zips: one for this computer and one for the "
         "other office computers.")

# Conclusion -----------------------------------------------------------------------------------
s = new(dark=True)
title(s, "Conclusion", None, dark=True)
bullets(s, 0.8, 1.7, 7.4, 4.6, ["One clear flow from event request to booking and payment",
                                 "Each team sees its own to-do list and only its own data",
                                 "Prices, profit and alerts are calculated automatically",
                                 "Security enforced in the app and in PostgreSQL",
                                 "C++ and Qt 6 with PostgreSQL, tested and packaged for the office"],
        size=19, color=WHITE, dot=BRASS_L, gap=16)
rect(s, 8.8, 1.7, 3.95, 4.6, PANEL, MSO_SHAPE.ROUNDED_RECTANGLE)
text(s, 9.1, 1.95, 3.4, 0.4, "Next steps", size=20, bold=True, color=BRASS_L)
bullets(s, 9.1, 2.55, 3.4, 3.6, C.FUTURE, size=15, color=WHITE, dot=BRASS_L, gap=12)
text(s, 0.8, 6.5, 11, 0.4, "Thank you", size=20, bold=True, color=BRASS_L)
footer(s, n, dark=True)
notes(s, " ".join(C.CONCLUSION))

prs.core_properties.title = "%s - Project presentation" % C.APP
prs.core_properties.author = C.APP
prs.save(OUT)
print("Deck written:", OUT, "slides:", n)

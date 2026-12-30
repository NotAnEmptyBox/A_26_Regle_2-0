# Morse code legend for the BACK silkscreen (B.SilkS) of the ruler PCB.
# Run from KiCad's PCB editor: Tools > Scripting Console, then:
#   exec(open(r"C:\path\to\morse_legend.py").read())
# Everything is created as ONE group named "MorseLegend" (click it, press M to move).
# Dots are filled circles and dashes thick lines so they stay readable on silkscreen.
# Letters are mirrored text, so the legend reads correctly when you flip the board.
import pcbnew

board = pcbnew.GetBoard()
mm = pcbnew.FromMM

# ---------------- placement: edit these ----------------
BOARD_RIGHT = 228.5   # x of the board's RIGHT edge on the front view (mm)
VIEW_X0 = 5.0         # distance from that edge to the start of the legend
Y0 = 77.5             # y of the first row (centre of the text)
ROWS = 13             # rows per column (more rows = narrower but taller)
SCALE = 0.55          # 1.0 = first version. Text never goes below 0.8 mm / 0.15 mm
                      # (about the smallest silkscreen most fabs print legibly)

# ---------------- sizes (derived from SCALE) ----------------
S = SCALE
TEXT_H = max(0.8, 1.2 * S)     # letter height
TEXT_T = max(0.15, 0.18 * S)   # letter stroke thickness
DOT = max(0.35, 0.6 * S)       # dot diameter = dash thickness
DASH = 1.8 * S                 # dash length
GAP = 0.7 * S                  # gap between dots/dashes
CODE_DX = 3.2 * S              # offset from the letter to its code
ROW_PITCH = max(1.4, 2.4 * S)  # spacing between rows
COL_W = 16.0 * S               # width of each column

LAYER = pcbnew.B_SilkS

MORSE = [
    ("A", ".-"), ("B", "-..."), ("C", "-.-."), ("D", "-.."), ("E", "."),
    ("F", "..-."), ("G", "--."), ("H", "...."), ("I", ".."), ("J", ".---"),
    ("K", "-.-"), ("L", ".-.."), ("M", "--"), ("N", "-."), ("O", "---"),
    ("P", ".--."), ("Q", "--.-"), ("R", ".-."), ("S", "..."), ("T", "-"),
    ("U", "..-"), ("V", "...-"), ("W", ".--"), ("X", "-..-"), ("Y", "-.--"),
    ("Z", "--.."),
    ("0", "-----"), ("1", ".----"), ("2", "..---"), ("3", "...--"), ("4", "....-"),
    ("5", "....."), ("6", "-...."), ("7", "--..."), ("8", "---.."), ("9", "----."),
    (".", ".-.-.-"), (",", "--..--"), ("?", "..--.."), ("'", ".----."),
    ("!", "-.-.--"), ("/", "-..-."), ("(", "-.--."), (")", "-.--.-"),
    (":", "---..."), ("=", "-...-"), ("+", ".-.-."), ("-", "-....-"),
    ("@", ".--.-."), ('"', ".-..-."),
]

# remove a previous run of this script
for g in list(board.Groups()):
    if g.GetName() == "MorseLegend":
        for item in list(g.GetItems()):
            board.Remove(item)
        board.Remove(g)

group = pcbnew.PCB_GROUP(board)
group.SetName("MorseLegend")
board.Add(group)


def bx(x_view):
    # seen from the back, x grows leftwards on the front-view coordinates
    return BOARD_RIGHT - x_view


def add(item):
    board.Add(item)
    group.AddItem(item)


def label(x_view, y, txt, h=None):
    h = h or TEXT_H
    t = pcbnew.PCB_TEXT(board)
    t.SetText(txt)
    t.SetLayer(LAYER)
    t.SetMirrored(True)
    t.SetTextSize(pcbnew.VECTOR2I(mm(h), mm(h)))
    t.SetTextThickness(mm(TEXT_T))
    t.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_LEFT)
    t.SetVertJustify(pcbnew.GR_TEXT_V_ALIGN_CENTER)
    t.SetPosition(pcbnew.VECTOR2I(mm(bx(x_view)), mm(y)))
    add(t)


def dot(x_view, y):
    c = pcbnew.PCB_SHAPE(board)
    c.SetShape(pcbnew.SHAPE_T_CIRCLE)
    cx = mm(bx(x_view + DOT / 2))
    c.SetStart(pcbnew.VECTOR2I(cx, mm(y)))
    c.SetEnd(pcbnew.VECTOR2I(cx + mm(DOT / 2), mm(y)))
    c.SetFilled(True)
    c.SetWidth(0)
    c.SetLayer(LAYER)
    add(c)


def dash(x_view, y):
    s = pcbnew.PCB_SHAPE(board)
    s.SetShape(pcbnew.SHAPE_T_SEGMENT)
    s.SetStart(pcbnew.VECTOR2I(mm(bx(x_view + DOT / 2)), mm(y)))
    s.SetEnd(pcbnew.VECTOR2I(mm(bx(x_view + DASH - DOT / 2)), mm(y)))
    s.SetWidth(mm(DOT))
    s.SetLayer(LAYER)
    add(s)


def code(x_view, y, pattern):
    cur = x_view
    for ch in pattern:
        if ch == ".":
            dot(cur, y)
            cur += DOT + GAP
        else:
            dash(cur, y)
            cur += DASH + GAP


# ---- the table: letters, numbers, symbols, filled column by column ----
for idx, (ch, pat) in enumerate(MORSE):
    col, row = divmod(idx, ROWS)
    x = VIEW_X0 + col * COL_W
    y = Y0 + row * ROW_PITCH
    label(x, y, ch)
    code(x + CODE_DX, y, pat)

ncols = len(MORSE) // ROWS + (1 if len(MORSE) % ROWS else 0)
table_w = ncols * COL_W
table_h = ROWS * ROW_PITCH

# ---- the rules block, to the right of the table ----
RX = VIEW_X0 + table_w + 3 * S
CODE_OFF = 11 * S
r = 0


def row_y():
    return Y0 + r * ROW_PITCH


label(RX, row_y(), "MORSE CODE RULES", max(TEXT_H, 1.4 * S)); r += 1
dot(RX, row_y()); label(RX + 2.2 * S, row_y(), "= 1 unit (dot)"); r += 1
dash(RX, row_y()); label(RX + 2.2 * S, row_y(), "= 3 units (dash)"); r += 1
label(RX, row_y(), "Gap inside a letter = 1 unit"); r += 1
label(RX, row_y(), "Gap between letters = 3 units"); r += 1
label(RX, row_y(), "Gap between words = 7 units"); r += 1
label(RX, row_y(), "SOS"); code(RX + CODE_OFF, row_y(), "...---..."); r += 1
label(RX, row_y(), "Error"); code(RX + CODE_OFF, row_y(), "........"); r += 1
label(RX, row_y(), "Start (KA)"); code(RX + CODE_OFF, row_y(), "-.-.-"); r += 1
label(RX, row_y(), "End (AR)"); code(RX + CODE_OFF, row_y(), ".-.-."); r += 1

rules_w = 30 * 0.8 * TEXT_H   # longest rules line is about 30 characters
print("Table: about %.0f x %.0f mm. Rules block: about %.0f mm wide. Total: about %.0f x %.0f mm"
      % (table_w, table_h, rules_w, table_w + 3 * S + rules_w, max(table_h, 10 * ROW_PITCH)))
pcbnew.Refresh()
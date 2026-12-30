import pcbnew
board = pcbnew.GetBoard()
mm = pcbnew.FromMM

X0, Y0 = 74.56, 74.2   # start of ruler, just inside the top edge
LENGTH = 150           # ruler length in mm
LAYER = pcbnew.F_SilkS
W = 0.15               # line width
CLEAN_OLD = True       # delete the first run's ticks/labels in this strip

MM_LEN, HALF_LEN, CM_LEN = 1.0, 1.8, 3.0
TEXT_SIZE = 0.75

if CLEAN_OLD:
    for d in list(board.GetDrawings()):
        if d.GetLayer() != LAYER:
            continue
        p = d.GetPosition()
        x, y = pcbnew.ToMM(p.x), pcbnew.ToMM(p.y)
        if X0 - 1 <= x <= X0 + LENGTH + 1 and Y0 - 0.5 <= y <= Y0 + 8:
            board.Remove(d)

group = pcbnew.PCB_GROUP(board)
group.SetName("Ruler")
board.Add(group)

def line(x1, y1, x2, y2):
    s = pcbnew.PCB_SHAPE(board)
    s.SetShape(pcbnew.SHAPE_T_SEGMENT)
    s.SetStart(pcbnew.VECTOR2I(mm(x1), mm(y1)))
    s.SetEnd(pcbnew.VECTOR2I(mm(x2), mm(y2)))
    s.SetLayer(LAYER)
    s.SetWidth(mm(W))
    board.Add(s)
    group.AddItem(s)

def label(x, y, txt):
    t = pcbnew.PCB_TEXT(board)
    t.SetText(txt)
    t.SetPosition(pcbnew.VECTOR2I(mm(x), mm(y)))
    t.SetLayer(LAYER)
    t.SetTextSize(pcbnew.VECTOR2I(mm(TEXT_SIZE), mm(TEXT_SIZE)))
    t.SetTextThickness(mm(0.15))
    t.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_LEFT)
    t.SetVertJustify(pcbnew.GR_TEXT_V_ALIGN_CENTER)
    board.Add(t)
    group.AddItem(t)

for i in range(LENGTH + 1):
    x = X0 + i
    if i % 10 == 0:
        length = CM_LEN
        if i > 0:
            label(x + 0.15, Y0 + 1.55, str(i // 10))
    elif i % 5 == 0:
        length = HALF_LEN
    else:
        length = MM_LEN
    line(x, Y0, x, Y0 + length)

pcbnew.Refresh()
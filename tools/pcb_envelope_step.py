"""KiCad board -> light STEP model for interference checks in CAD.

KiCad's own STEP export places every part as its own body (about 130 for the
cluster). That makes OnShape slow. This script replaces parts by boxes:

  hybrid (default)  board + all small parts fused into one body,
                    connectors in REAL stay real models (one body each).
  --collision       board + every part as a box, fused into one body.

A box covers the part's 3D model in X/Y. It reaches from the board top to the
model's full height, also where KiCad sinks a model into the board (0402).
So the check errs on the safe side.

Parts without a 3D model are skipped, except those in NO_MODEL: they get a box
over their courtyard. The skipped ones are listed.

Origin of the output: board centre in X/Y, board bottom at Z = 0.

usage:  python pcb_envelope_step.py <board.kicad_pcb> <out.step> [--collision]
e.g.    python pcb_envelope_step.py ../pcb/cluster-pcb/cluster-pcb.kicad_pcb \\
            cluster-pcb-hybrid.step

Needs kicad-cli, KiCad's pcbnew module and build123d. pcbnew comes with KiCad,
so the venv must see the system packages:
    python3 -m venv --system-site-packages ~/.venvs/cad
    ~/.venvs/cad/bin/pip install build123d
    ~/.venvs/cad/bin/python pcb_envelope_step.py ...
"""
import os
import subprocess
import sys
import tempfile

import pcbnew
from build123d import Box, Color, Compound, Pos, export_step, import_step

# Connectors kept as real models in hybrid mode: part of the model name -> label, colour
REAL = {
    "FGS-XJ":  ("AFC01 FFC ZIF",       Color(0.97, 0.97, 0.97)),
    "FH34SRJ": ("FH34SRJ display ZIF", Color(0.49, 0.49, 0.49)),
    "HDGC":    ("HDGC terminal",       Color(1.0, 1.0, 1.0)),
}
# Footprints without a 3D model that still need a box: part of the footprint name -> height in mm
NO_MODEL = {
    "PinSocket_1x05_P1.27mm": 4.4,
}
ENVELOPE_COLOUR = Color(0.10, 0.10, 0.10)
OVERLAP = 0.02          # boxes start this far inside the board, so the union is one solid


def kicad_step(board_file, tmp):
    """The full STEP export of KiCad: board body plus all placed 3D models."""
    out = os.path.join(tmp, "kicad.step")
    subprocess.run(["kicad-cli", "pcb", "export", "step", "--subst-models", "-f",
                    "-o", out, board_file], check=True, capture_output=True)
    return import_step(out)


def model_box(shape, part_base):
    """X/Y extent and top of one placed model, as (x0, y0, x1, y1, top)."""
    bb = shape.bounding_box()
    height = bb.max.Z - bb.min.Z
    top = max(bb.max.Z, part_base + height) if bb.min.Z < part_base else bb.max.Z
    return bb.min.X, bb.min.Y, bb.max.X, bb.max.Y, top


def no_model_boxes(board, step_board, part_base):
    """Boxes for footprints in NO_MODEL, and the references of all other parts without a model."""
    # KiCad's STEP uses Y = -Y of the layout. Shift by the difference of the two board outlines.
    edges = board.GetBoardEdgesBoundingBox()
    sbb = step_board.bounding_box()
    dx = sbb.min.X - edges.GetX() / 1e6
    dy = sbb.max.Y + edges.GetY() / 1e6
    boxes, skipped = [], []
    for fp in board.GetFootprints():
        if any(m.m_Show for m in fp.Models()):
            continue
        height = next((h for k, h in NO_MODEL.items() if k in fp.GetFPIDAsString()), None)
        if height is None:
            skipped.append(fp.GetReference())
            continue
        r = fp.GetCourtyard(pcbnew.F_CrtYd).BBox()
        boxes.append((r.GetX() / 1e6 + dx, -r.GetBottom() / 1e6 + dy,
                      r.GetRight() / 1e6 + dx, -r.GetY() / 1e6 + dy, part_base + height))
    return boxes, skipped


def real_part(shape, board_top):
    """One connector as one solid. A 0.1 mm pad layer joins pins and housing."""
    bb = shape.bounding_box()
    z0, z1 = board_top + 0.01, 1.62
    pad = Pos((bb.min.X + bb.max.X) / 2, (bb.min.Y + bb.max.Y) / 2, (z0 + z1) / 2) * \
        Box(bb.max.X - bb.min.X, bb.max.Y - bb.min.Y, z1 - z0)
    return pad.fuse(*shape.solids()).clean()


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if len(args) != 2:
        sys.exit(__doc__)
    board_file, out_file = args
    collision = "--collision" in sys.argv

    with tempfile.TemporaryDirectory() as tmp:
        step = kicad_step(board_file, tmp)
    board = next(ch for ch in step.children if (ch.label or "").endswith("_PCB"))
    board_top = board.bounding_box().max.Z      # top of the board body
    layout = pcbnew.LoadBoard(board_file)
    part_base = layout.GetDesignSettings().GetBoardThickness() / 1e6   # parts sit here: body + copper + mask

    boxes, real = [], []
    for ch in step.children:
        if ch is board:
            continue
        key = next((k for k in REAL if k in (ch.label or "")), None)
        if key and not collision:
            real.append((key, ch))
        else:
            boxes.append(model_box(ch, part_base))
    extra, skipped = no_model_boxes(layout, board, part_base)
    boxes += extra

    solids = [Pos((x0 + x1) / 2, (y0 + y1) / 2, (board_top - OVERLAP + top) / 2) *
              Box(x1 - x0, y1 - y0, top - board_top + OVERLAP)
              for x0, y0, x1, y1, top in boxes]
    envelope = board.solids()[0].fuse(*solids).clean()

    bb = board.bounding_box()
    move = Pos(-(bb.min.X + bb.max.X) / 2, -(bb.min.Y + bb.max.Y) / 2, -bb.min.Z)
    envelope = move * envelope
    envelope.label = "collision model" if collision else "envelope"
    envelope.color = ENVELOPE_COLOUR
    bodies = [envelope]
    for key, shape in real:
        part = move * real_part(shape, board_top)
        part.label, part.color = REAL[key]
        bodies.append(part)

    export_step(Compound(children=bodies, label=os.path.splitext(os.path.basename(out_file))[0]),
                out_file)
    count = sum(len(b.solids()) for b in bodies)
    print(f"{out_file}: {count} bodies, {len(boxes)} boxes, {len(real)} real parts")
    if skipped:
        print("no 3D model, skipped:", ", ".join(sorted(skipped)))


if __name__ == "__main__":
    main()

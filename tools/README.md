# Tools

Helper tools for the design work. None of them is part of the firmware.

| Tool | What it does |
| --- | --- |
| [`clock-grid-mockup.html`](clock-grid-mockup.html) | To-scale mockup of the front, with clock-hand animations. Open it in a browser. |
| [`RS485_impedance_cheatsheet.html`](RS485_impedance_cheatsheet.html) | RS485 impedance, step by step. Open it in a browser. |
| [`pcb_envelope_step.py`](pcb_envelope_step.py) | Turns a KiCad board into a light STEP model for interference checks in CAD. |

## pcb_envelope_step.py

KiCad's STEP export places every part as its own body. For the cluster PCB that's about 130 bodies, which makes OnShape slow. This tool replaces the parts by boxes.

| Mode | Result | Cluster PCB |
| --- | --- | --- |
| Hybrid (default) | Board and small parts fused into one body. The connectors stay real models, one body each. | 14 bodies, 27 MB |
| `--collision` | Board and every part as a box, fused into one body | 1 body, 2 MB |

How the boxes are built:
- A box covers the part's 3D model in X/Y.
- It reaches from the board top to the model's full height. That also holds where KiCad sinks a model into the board, like the 0402 parts. So the check errs on the safe side.
- Parts without a 3D model are skipped and listed at the end of the run. Exceptions get a box over their courtyard: they're listed in `NO_MODEL` at the top of the script, for example the 1.27 mm SWD sockets.
- The connectors that stay real in hybrid mode are listed in `REAL`.

The output's origin is the board centre in X/Y, with the board bottom at Z = 0.

### Setup (once)

The tool needs `kicad-cli` and KiCad's `pcbnew` module, both of which come with KiCad. It also needs [build123d](https://github.com/gumyr/build123d), a Python CAD library on top of the OpenCascade kernel. The venv must see KiCad's module, so create it with `--system-site-packages`:

```bash
python3 -m venv --system-site-packages ~/.venvs/cad
~/.venvs/cad/bin/pip install build123d
```

build123d is about 100 MB.

### Run

From the repo root:

```bash
~/.venvs/cad/bin/python tools/pcb_envelope_step.py pcb/cluster-pcb/cluster-pcb.kicad_pcb cluster-pcb-collision.step --collision
```

- Leave out `--collision` for the hybrid model.
- The second path is the output file. Write it outside the repo, so the STEP doesn't end up in git.
- A run takes about 30 s. At the end it prints the number of bodies and the parts without a 3D model.

### Errors

| Error | Cause |
| --- | --- |
| `No module named 'pcbnew'` | The venv was made without `--system-site-packages`, or with a different Python than KiCad's. Delete `~/.venvs/cad` and create it again with plain `python3`. |
| `kicad-cli: not found` | KiCad's command-line tool isn't on the PATH. |
| A part is missing or listed as "no 3D model" | Its model file isn't found under the KiCad 3D model paths. Check the footprint's 3D settings in KiCad. |

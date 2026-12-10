# Distributed Life experiment

Initial fixed-edge 8x8 Conway board, packed one byte per row, bit 0
at x=0. Three stripes contain 3, 3 and 2 output rows, respectively.
Each work unit contains the previous generation's adjacent row above
and below the stripe (zero at the outside edge). Every worker reads
the same generation; the Mac joins only complete, verified results.
The host reference independently recomputes all stripes for initial
qualification. No performance claim is made.

    python3 tools/hb_life_cluster.py --model --generations 8

Model mode does not contact hardware. The physical mode requires an
idle paired Gizmo/OS link2 shell, an idle Pico/OS shell with the new
hblife commands, and explicit local addresses:

    python3 tools/hb_life_cluster.py --gizmo-host DEVICE --pico-port PORT --bind MAC_IPV4 --generations 1

The Mac computes its stripe locally. The Pico serial console starts
hblifework; its input rows and output bytes actually travel over Wi-Fi
using the bounded HB Link room. GizmoLink transfers a generated trusted
native program over the authenticated LAN connection; the 65C02 invokes
the VGA coprocessor Life service and returns only the interior rows.
Without --bind, the Pico command receives and returns its rows via USB
serial instead, which is useful for isolating network faults.

A worker failure or incorrect result aborts the generation without
substitution. Only the active Pico job's token and expected result
length are accepted; identical retry submissions are idempotent.
The job is cleared when finished, including on failure. A private
LAN room is not a strong device identity or encrypted channel.
It carries only bounded non-sensitive cell data, no remotely supplied
commands or executables. GizmoLink remains separately paired.

Host qualification: 1000 random board partitions, 256 successive
cluster generations, compiled Pico C worker comparisons, native CPU/C
coprocessor model, and work/result HTTP framing and stale tokens.
Physical Gizmo/OS stripe execution was blocked before launch by the
busy shell. The new Pico/OS worker firmware is compiled, not flashed.
This is a separate research tool, not yet graphical TesseraGrid integration,
direct peer-to-peer mesh networking or a general distributed scheduler.

## Physical qualification — December 5, 2026

Pico/OS candidate b864fe29, UF2 SHA-256
8b715e3f734348dc11dbc03285a94fcb3c95edde400c21c78c7b17abbd7ab075,
was flashed after verification against the approved recovery firmware;
independent flash verification passed. Gizmo/OS link2 remained installed.
The physical three-node coordinator completed generation 1, changing
packed board 0004080e00000000 to 00000a0c04000000, exact reference match.
Elapsed 35.243 seconds including serial trigger, network operations,
Gizmo native program build and upload, and verification. USB triggered
Pico's Wi-Fi job; its work and result used Wi-Fi. Gizmo used the paired
wireless management connection and native VGA computation service.
This is one verified generation, not a performance or endurance test.

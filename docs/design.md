# Console preview

The 1800 × 1080 drawing puts Smolnikov's signal panel (1961, foldout
II.7, M329) above the desk (II.8, M330). The numbering and groups follow
the drawings. The line weight, lettering, spacing, meter scale, clock and
switch outlines are simplified for small displays. The cream paper and
amber lights are presentation choices. The two preview states are static
examples with no historical timing or electrical meaning.

## Renderer

The Windows host owns a `ConsoleState` with indexed lamp and control
arrays, clock hands, voltage and selector positions. Each frame is drawn
from that state without any emulator dependency. Bank identifiers give the
least significant bit first. Keyboard columns run from left to right with
the digit value as the index within a column.

The host fits both plates with one integer scale. Zoom changes the scale
and scrollbars move the origin. A compatible bitmap caches only the
viewport, so the bitmap size does not increase with zoom. The host draws
directly to the window if the buffer cannot be allocated or a client
dimension exceeds 4096 pixels. Stroke paths and a small 3 × 5 grid supply
the Russian inscriptions independently of the Windows locale.

## Verification

The 38,912-byte preview was built with Open Watcom 2 on Linux x86-64.
The 32-bit Windows GUI subsystem version is 4.0. Imports are limited to
KERNEL32, USER32 and GDI32. The compiler targets 386 instructions with
software floating point. The object-code checks cover the application
modules. A physical 386 without an FPU has not been tested.

| Environment | Result |
| --- | --- |
| [Wine 10, 1024 × 768](console.png) | Both states, actual size, zoom, pan, About, resize, maximize and exit passed |
| [Wine 10, 1920 × 1080](desk.png) | Same checks passed. The fit view reproduced the original pixels after resizing |
| Wine 10, instrumented build | 32 resize and repaint cycles, zero failed GDI releases and zero tracked objects left after shutdown |
| Windows 95 4.00.950, English | Launch, demonstration, actual size, scrolling, About and exit passed at 640 × 480 with 16 colors |

The Windows 95 test used QEMU 10.2.1 with a Pentium CPU, 32 MiB RAM,
Cirrus VGA, no network and a disposable overlay over an existing disk.
The display driver rejected a higher mode. Windows 95 at 1024 × 768
and 256 colors remains unverified. At 640 × 480 some captions are
hidden in the overview. Press **1** and use the arrow keys to inspect
the drawing.

![Windows 95 overview](win95.png)

![Windows 95 at actual size after scrolling](win95-detail.png)

To repeat the guest check, boot an isolated Windows 95 installation on a
disposable disk, copy the single executable via a data floppy, and launch
it from Run. Toggle **D**, press **1**, scroll right and down, open
Help → About, dismiss it, press **0** and use File → Exit. Check the
Cyrillic legends, the return to fit view and the return to the desktop.
No guest image is included.

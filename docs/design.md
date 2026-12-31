# Native console

The 1800 × 1080 drawing puts Smolnikov’s signal panel (1961, foldout
II.7, M329) above the desk (II.8, M330). The line weight, lettering,
spacing, meter scale, clock and switch outlines are simplified for small
displays. The cream paper and amber lights are presentation choices.

## Machine and controls

The [pinned core](../third_party/dac-emulation) owns arithmetic, drum,
transfer state, timing and printer events. The Win32 session owns button
states, power, time pacing and the mapping from registers to lamps. A
single message loop serializes UI and machine changes. A timer advances
a bounded batch of tacts. Real time compares integer elapsed nanoseconds
with a budget from unsigned tick differences. A mechanical wait may
advance the displayed time in one tact. Long UI stalls do not accumulate
unlimited work. During normal and fast execution the renderer uses the
core’s accumulated lamp exposure. Slow and stopped views show samples.

The interface follows the [DAC device notes](https://github.com/ddanila/ural-1/blob/1bc6b44/evidence/devices.md).
Control references are Zhdanyuk, *Control panel manual*, pp. 3–6
(Z4–7), pp. 10–12 (Z11–13), p. 15 (Z16) and pp. 17–19 (Z18–20).
Power and meter references are the 1958 *Technical description*, second
[archive file](https://archive.org/details/cia-readingroom-document-cia-rdp81-01043r004100090001-2),
B9 p. 12, B25 p. 28 and B27 fig. 14.21. Warm-up duration, nominal
readings, the clock controls and the automatic powered start are DAC
interface conventions. The two-click erase delay is a mouse adaptation.

Rendering and hit testing use the same coordinates. Keyboard columns
run from left to right with the digit as the index within a column.
Zoom and scroll change the viewport. A compatible bitmap caches only
the viewport, with incremental lamp and clock updates. A client dimension
above 4096 pixels or a failed allocation switches to direct drawing.
Stroke paths and a small grid supply Cyrillic independently of the locale.

## I/O

The host parses a replacement tape into separate storage before swapping
it in. A core commit event marks magnetic media dirty. Saves write a
temporary sibling and move the previous destination aside until replacement
succeeds. The error dialog identifies a remaining recovery copy if a
rollback fails. This protects against ordinary write errors. A power loss
between renames can still interrupt replacement.

The printer keeps a 256-line tail and spools completed pages to the
temporary directory. The read-only edit control displays one page, keeping
even a long job within legacy edit-control limits. Export includes all pages.
If spooling fails, the machine pauses and keeps the remaining lines of that
event available to Save all. Tear off resets the spool.

## Verification

Run `make check` from the repository root. The Watcom executable is a
117,248-byte i386 Windows GUI program with subsystem version 4.0.
The import audit covers KERNEL32, USER32, GDI32 and COMDLG32. The
object checks cover the CPU, session, storage, printer, renderer and
window code. A physical 386 without an FPU remains untested.

| Environment | Result |
| --- | --- |
| Host C compiler and Open Watcom 2 under Wine | Byte-identical v1 traces for 3,745 tacts across Division, Addition, Loop, Magnetic recording and 2,000 tacts of Film |
| Watcom operator tests | Manual entry, interlocks, power, tick wrap, all speeds, recording, interrupted writes, playback, canceled eject, failed replacement, mixed cells and 819 exported lines passed |
| [Wine 10, 1024 × 768](console.png) and [1920 × 1080](desk.png) | Zoom, scrolling, About, resize, maximize, division, stepping and exit passed |
| Wine instrumented renderer | 32 resize and repaint cycles, zero failed GDI releases and zero tracked objects left |
| Windows 95 4.00.950, English | Launch, real-time division, fast addition with single steps, recording, save, reopen, playback and exit at 640 × 480 with 16 colors |

The Windows 95 check uses QEMU 10.2.1, a Pentium CPU, 32 MiB RAM,
Cirrus VGA, no network and a disposable disk overlay. To repeat, copy
the executable via a data floppy, run it and follow the Division,
Addition and magnetic examples in the [guide](../README.md). Check
the printed lines and halt addresses, then exit to the desktop.
Windows 95 at 1024 × 768 remains unverified. The guest driver only
offered 640 × 480. Some captions are hidden at that scale. Use **1**
and scroll to inspect them. No guest image is included.

![Windows 95 before initial start](win95.png)

![Printer after division, addition, recording and playback](win95-detail.png)

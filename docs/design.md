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
Zoom and scroll change the viewport. One compatible bitmap caches the
viewport and its optional detail strip. The main view updates lamps and
clock incrementally. The strip reuses its image when the framed item,
caption, draft column and relevant instrument state are unchanged. A client dimension
above 4096 pixels or a failed allocation switches to direct drawing.
The [drafting alphabet](../src/lettering.txt) supplies four raster sizes
(3 × 5, 3 × 7, 4 × 7 and 5 × 7) and a stroke drawing for each glyph. At ten pixels high
with at least seven pixels of pitch the renderer switches to polylines.
At the smallest sizes it omits long captions that cannot fit. A Python build step
flattens the DAC plate curves into integer coordinates for GDI. No SVG
reader or installed Cyrillic typeface is required.

## Console audit

The operator interface uses the labels and grouping from Smolnikov
(1961), foldouts II.7–8. The table maps the Win32 controls to the
numbered pages checked alongside the plates. For the distinctions between
the illustrated machine and DAC, see the [research transcription](https://github.com/ddanila/ural-1/blob/1bc6b44/reference/transcriptions.md#m94104-and-m329331--smolnikov-1961).

| Area | Win32 mapping | Reference |
| --- | --- | --- |
| Register lamps | 37 accumulator, 36 arithmetic, 36 control, 5 decoder, 11 counter, 18 command, φ and ω | II.7 and pp. 94–96 |
| Mode lamps | 8 activity, 3 stop causes and 5 auxiliary indicators. The power fault and service lenses stay dark. The perforation indicator follows the foldout | II.7 and p. 96 |
| Stop and overflow | Address enable plus 11 bits, block, clear and stop. Block takes priority | II.8 and pp. 96–97 |
| Printing | Program I and II, octal/decimal selector and accumulator print. The second decimal selector is in Machine | II.8 and pp. 98–100 |
| Transfer and inspection | 7 transfer switches and 12 control address switches | II.8 and pp. 100–101 |
| Drum and transports | Write inhibits, access stops, two erase buttons, repeat and command hold | II.8 and pp. 101–102 |
| Command row | Initial start, reset, stop, run, step and skip. F8 is a modern single-tact operation | II.8 and p. 102 |
| Keyboard | 144 digits, two signs, release and transfer for each bank | II.8 and pp. 102–103 |
| Supply and time | Six power buttons, two selectors and two clock knobs. The three supply lights indicate the current sequence | II.7–8 and the power and timing references above |

The renderer keeps the physical press separate from a latched selection.
The same interlock check drives the cursor, disabled outlines, hints and
action handler. A register hint reads the current machine value. Its
bit can differ from the brightness accumulated over the preceding frame.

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

## Software library

The build checks the hashes of 17 DAC files, reference data and debugger mappings in
`software/`. It packs repeated punched rows and stores only nonzero drum
halves. It reconstructs the complete reference drum and checks its SHA-256
against the DAC bundle before generating C data. No network, Python or
external data is required at runtime.

For a deliberate refresh, use sibling checkouts of `dac` and `ural-1` at
the revisions in [software.py](../tools/software.py). Follow the research
project's setup and run `make workloads` there. Run
`python3 tools/software.py --import` here after creating `build/`.
Review the new inputs and digests before committing.

The browser groups four standard routines, one PFK loader, three Era jobs,
three applications and five exercises among 105 catalogue entries.
A guide moves the stopped session aside and uses separate media and paper.
On return, the session's wall-clock timers shift by the time spent away.
The native C checks compare the halt, tact count, PC, S, R, overflow,
all 2,048 drum halves and ordered output. The translator also checks its
halt and each recorded zone and half before reloading the actual output
in the research project's paired UMT format. The final summaries display
the catalogue interpretation of the verified state. The original catalogue
records model disagreements for `lib-sincos`, `lib-tan` and `linear`.

## Debugger

The Win32 session observes the pinned core's tact events. Execute stops
are checked before a new instruction. Resuming a hit suppresses that
check once. Write stops use the reported half-word range after the tact.
Printing, example verification and machine stop handling take precedence.
The debugger leaves the console's physical address stop independent.
Read watchpoints and program editing are outside the debugger.

The core's completion event closes an instruction record, including idle
and transfer tacts. The 4,096-entry heap ring formats only visible or
exported rows. A continuous recording writes completed rows separately.
The displayed time uses milliseconds. Trace stop numbers use the pinned
`ural1_stop` enumeration. Switch to Details for the instruction card,
sign triggers and device state. Change marks accumulate until cleared,
a new run starts or the session is restored.

The importer generates `software/debug.json` from the pinned instruction
card, assembler, listing files and workload manifests. For standard
routines, the live magnetic job places the caller at 0033 and the routine
at 0600. The direct listing uses 0020 and 1200. For overlays the importer
associates each line with its module's code zone. The debugger records
the supplying magnetic zone per drum half and checks the raw word before
highlighting. Loader code, overwritten words and ambiguous mappings can
have no source highlight. Breakpoints apply to physical drum addresses
across overlays.

## Session files

U1S version 1 starts with the four bytes `U1S\0` and a little-endian
32-bit version. The field order is defined in [snapshot.c](../src/snapshot.c).
It stores explicit scalar values, bounded media arrays, panel state,
relative timer ages, the unfinished trace entry, debugger stops and
length-prefixed paper rows. A trailing Adler-32 detects accidental damage.
Reading requires a supported version, validated ranges and transfer
bounds, a matching checksum and exact end of file.

Opening constructs a temporary session and separate paper spool, then
asks before replacing the console. Restored tape names are informational.
The normal magnetic Save command requests a new destination. Session
storage uses the same temporary-file replacement as magnetic saves.

The filename and change marker belong to the operator console.
After each successful open or save the application takes a comparison
copy of the machine, switches, media identities, debugger rules and
paper revision. It ignores window placement, running stopwatch display
updates and frame timing. The copy never owns or reads tape buffers.
Recording advances the CPU state. Each roll keeps its own last preserved
revision for the optional `WarnPaper` preference. These fields live
outside the U1S stream.

Listing navigation uses the same page boundaries and transliteration
as the viewer. Source line numbering omits the three display headings.
Drum and Trace searches compare machine fields directly. Trace selection
uses the sequence number, so it remains on the same instruction as the
ring advances. Once overwritten, the selection follows the oldest
remaining row until the operator selects another or resumes following.

## Presentation review

The [console details](gallery.md) follow the 1961 foldouts II.7 and II.8.
The small keyboard numerals and dense Cyrillic captions use a dedicated
seven-row condensed alphabet. The lamp sockets gain dark facets at larger
scales. The switch handle shortens during a press and a latched digit
keeps an underline. The clock hands, selector pointers and meter screw
remain readable in the two palette modes. These are drawing conventions.

The [DAC worker](https://github.com/ddanila/dac/blob/8ff4344/src/ural/worker.js)
accumulates exposure over machine time. The native renderer converts each
fraction to a byte and selects one of four lit shades. A frame without
new tacts keeps the preceding exposure. Slow and stopped frames sample
the current bits, including immediately after a speed change.
The [book panel](https://github.com/ddanila/dac/blob/8ff4344/src/ural/main.js)
combines magnetic reading and writing and separates perforation from
printing. Windows holds the print or perforation indication for 160 ms
so short events are visible. This interval is a UI choice.

Real mode budgets machine time against wall time. One tact may run ahead
during a mechanical wait. The next batch waits for the budget to catch
up. After a stall longer than 500 ms the native loop budgets only 50 ms.
The [DAC supply](https://github.com/ddanila/dac/blob/8ff4344/src/ural/power.js)
provides the warm-up convention of 150 seconds in Real and five seconds
at the other speeds. The historical references and limits of this
interpretation are listed above.

The renderer applies up to 100 ms of lamp persistence and 160 ms of
needle movement to a display copy while running in Real or Fast. Stop,
Slow and power loss show the current projection immediately. The drives
illustrate tape travel from machine time after start lag and use the core's
committed position on completion. The printer decorates its current page
using the first visible edit row and fixed-font height. The arrow follows
accepted output lines, including feeds. None of these graphics count as
physical measurements or change the shared core.

Keyboard entry projects a temporary bank onto the drawing. Enter replays
the release, digits, sign and transfer through the panel actions. The
draft has no effect on a saved machine. The printer tracks the last
viewed line per roll and suspends following before replacing selected text.

Mechanical sounds are optional. The application resolves waveOut functions
from WINMM.DLL in the Windows system directory on demand. The window timer
feeds three 384-sample blocks of unsigned 8-bit mono audio at 11,025 Hz.
Repeated events coalesce within a block. The effects use synthesized
pulses and noise and have no influence on emulation time or session files.

F1 illustrations and the F2 magnifier share a clipped console drawing. The guide
restores the desktop hit rectangles and lamp positions before returning.
The search covers 212 controls, 161 lamps and thirteen operating topics.
F1 matches every query term against the title, transliteration and
aliases. The hover popup reuses the control readings and operating
notes. It appears after 700 ms and yields to entry, dragging and F2.
Step summaries use the newest completed trace entry and current PC.
The step must have advanced the trace before a summary can appear.
The trace compares the selected instruction's two samples by XOR, with
three marks per octal digit and four per hexadecimal flag digit.

The optional `[View]` section of `URAL1.INI` stores presentation state,
confirmation preferences and, only by opt-in, six recent paths with file
types. Recent opens use the ordinary loaders and media safeguards.
Each window stores its normal rectangle and maximize flag. On launch
the rectangle is clamped to the available work area. The INI is written
in one pass on exit. Both Windows 95 displays restored a zoomed, scrolled
view on relaunch and saved fit mode after Reset layout. Each view is
created on demand. The debugger displays compact trace rows and uses
the selected history entry for the comparison below them. Copy, export
and recording retain the complete text format. The owner-drawn list
compares visible rows against their last painted text before invalidating
individual rectangles. The list box handles selection and scrolling.
A resize refreshes the grid and keeps the selected trace row in view.

The presentation keys `Workspace` (0 Console, 1 Operator, 2 Research),
`Hints` (default 1) and `Introduction` (default 0, set on first launch)
are optional. A preset saves floating window placements in memory before
moving any tool. Exiting while tiled writes these floating rectangles
and the preset number. Startup recomputes tiles from the current work
area. Below 1024 × 640 usable pixels, windows remain independent.

`DetailMask` uses flag values 1, 2 and 4 for Console, Operator and Research
respectively. The default is 6. `PinnedInstrument` stores a control or
lamp index, with −1 for automatic tracking. The strip uses 140 to 244
pixels of spare height in fit mode. Rendering a close-up preserves the
main drawing’s hit rectangles. Framing uses foldout coordinates for
instrument groups and suppresses inscriptions that would cross the edge.
The free-moving F2 lens still follows the exact pointer position.

A printer search records the roll, line count, current page and selection.
Each timer tick reads at most one page. Output can continue while the
search wraps back to its starting position. A new search includes the
lines that arrived in the meantime.

The printer timer moves the edit control’s formatting rectangle and paper
gutters together over at most 144 ms. A burst shares one advance. The
roll accepts output immediately and scrolling or selection suspends
following. No animation offsets enter text exports or saved sessions.

## Verification

### Release 1.0.0

A clean checkout initialized the pinned core, downloaded and verified
Open Watcom 2 and built the executable. The distribution checks compare
the PE file and product versions with `VERSION`, check the About line,
verify the offline documentation links and recompute both archive hashes.
Use the published checksums for the distributed files. The Watcom linker
writes timestamps, so a separate build can have a different hash.

For the Windows 95 checks, the host extracted `URAL1.ZIP` and copied its
four files to a 1.44 MB floppy image for each QEMU guest. Both copies of
the executable matched the clean build byte for byte. On English Windows
95 4.00.950, [Explorer](win95-version.png) showed file version 1.0.0.0
and [About](about.png) showed 1.0.0. The [quick start](win95-readme.png)
opened in Notepad.

At 640 × 480 with 16 colors, Division printed `320000000000` and halted
at `0016`. Restoring a saved session returned to PC `0000`, then typing
`221345` and stepping reached `1345`. At 1024 × 768 with 256 colors,
Addition, Loop and `lib-sqrt` reached Verified. Relaunching restored the
Operator layout. Magnetic recording halted at `0033`. Reopening the
saved tape and running playback printed `320000000000` and halted at
`0030`, with 19 entries in the debugger trace.
The extracted build also ran at 120 dpi in Wine with
the standard and alternate system colors.

### Regression checks

Run `make check` from the repository root. The Watcom executable is a
552,448-byte i386 Windows GUI program with subsystem version 4.0.
The audit checks all six icon sets in the executable at 16 and 32 pixels and both 4 and 8 bits per pixel.
The audit of 175 imports covers KERNEL32, USER32, GDI32 and COMDLG32. The
object checks cover the CPU, session, storage, printer, sound, renderer and
window code. A physical 386 without an FPU remains untested.

| Environment | Result |
| --- | --- |
| Host C compiler and Open Watcom 2 under Wine | Byte-identical v1 traces for 3,745 tacts across Division, Addition, Loop, Magnetic recording and 2,000 tacts of Film |
| Watcom operator tests | Manual entry, interlocks, power, tick wrap, all speeds, recording, interrupted writes, playback, canceled eject, failed replacement, mixed cells and 819 exported lines passed |
| Wine 10 at 640 × 480, 800 × 600, [1024 × 768](console.png), 1280 × 960 and [1920 × 1080](desk.png) | Zoom, scrolling, F1, About, maximize, drag resize at widths of 1024 and above, division, stepping, printer, tape drives, library search, listing pagination, Era demo, guided Addition and exit passed |
| Watcom example tests | 16 jobs, two tutorials, 16 byte-exact UTF-8 exports, injected failures and 24 session restores with unsaved tape and 300 lines of paper passed |
| Watcom debugger and sessions | Decode, breakpoints, all 16 jobs with pauses, overlay mappings, 4,101-row recording, wraparound, failed recording, damaged files, paper and mid-transfer and division restores passed |
| Watcom search checks | Forward and reverse matches after ring wrap, write ranges, octal pairs, operands, changes, multiword filters and source navigation |
| Wine navigation at 1024 × 768 | Save, update, canceled exit, reopen, invalid and unsupported sessions, library filter, listing jump and search, debugger search, keyboard breakpoint toggle and paper warning |
| Wine debugger at all five resolutions | Debug example, pause at 0020, step to 0021 with listing follow, trace, rules and verified completion passed |
| Wine printer and entry | Valid and rejected octal pastes, selection across four pages, search in both directions during output, wraparound, missing text, unread count and invalid page handling |
| Wine at 120 dpi | Operator and Research at 1280 × 960. A test build also exercised alternate system colors for Help, About, Getting Started, the library and listing, the debugger and printer prompts |
| Wine layout tests | Pinned control and per-workspace detail after restart, tape window resized to 717 × 520, tile bounds, compact record indicator, workspace restart, restored floating placement, settings round trip, off-screen window, invalid values, reset, unavailable INI, recent files, toolbar, confirmations, animation and F1 help in six views |
| Watcom sound tests | Synthesized samples and bounded playback with 20,000 cues using a simulated output device |
| Wine console input | Octal and signed entry, correction, cancel, running and transfer interlocks, wheel anchoring and preserved selection across lines 256–257 |
| Windows 95 at both resolutions | Copied and pasted command 221345, ran Division, found 3200 on paper and opened [Go to page](win95-page.png) |
| Windows 95 operator checks at both resolutions | Signed entry, F1, pause during punched input, Division at 0016, trace, printer search, page prompt, keeping the roll with Enter at Tear off, blank magnetic tape, Shift+F10 and exit |
| Windows 95 workspace tests | Operator, Research, magnetic seek, recording and playback at zone 0011, Division at 0016 and restored Operator after relaunch at 1024 × 768. Floating fallback and Division with printer at 640 × 480 |
| Windows 95 under QEMU at both display settings | Entered 221345 and stepped to 1345, used F2, paused punched input and finished Division at 0016. Sound Blaster 16 output captured at 1024 × 768. Silent fallback verified at 640 × 480 |
| Wine redraw checks | Unchanged pinned detail and stopped debugger remain cached. Changing the pin or editing a visible drum word triggers a refresh. All instrument centers fit their groups and 21 representative frames have clear margins |
| Wine operator checks | Keyboard unpin after locating a button, signed draft, retained trace selection through tab switch and resize, and Enter preserving paper in the tear-off prompt |
| Wine instrumented renderer | 32 resize and repaint cycles including four minimize and restore pairs, zero failed GDI releases and zero tracked objects left |
| Windows 95 4.00.950, English at 640 × 480, 16 colors | Division, [perforation](win95.png), search, locate, toolbar, trace, canceled power-off and exit |
| Windows 95 at 1024 × 768 | [Division and printer](win95-print.png), [tape progress](win95-transfer.png), canceled reset during transfer, [trace at 0016](win95-trace.png), magnetic recording, save, reopen, playback at 0030, search, locate, toolbar and exit |
| Windows 95 at 640 × 480 | Saved a session, stepped, saved again, canceled exit and reopened at 1345. Canceled the [paper warning](win95-paper-warning.png), then exported Division and verified `320000000000` on disk |
| Windows 95 at 1024 × 768 | [Jumped to line 250](win95-line.png), found text, searched Drum, toggled a breakpoint and located PC 0013 from the [trace menu](win95-trace-menu.png) |
| [Windows 95 library](win95-era.png) | Search, page two of square, both tutorials, lib-sqrt, era-demo, production, Return to console and exit passed |
| [Windows 95 debugger](win95-trace.png) | Division trace with before and after values. Saved Addition at 0022, stepped, restored and resumed to 0026. Stopped the Era translator at 0020, followed two steps in the listing and resumed to Verified |

The instrumented build writes 25 fixed-clock frames to `build/fixture-*.png`
via the Pillow test. They cover power off, ready, command entry, running,
interlock, print, halt, warm-up, held controls, digit, lever and selector presses, five lens levels and twelve
paired selector and meter settings. The test checks caption rectangles for
overlap and clipping at 20 widths from 450 through 7200 pixels. It checks the centers
of 212 controls and 161 signal lamps at fit size and at 25% intervals through 400%.
It also compares an incremental instrument update to a full redraw
byte for byte and tests a canceled drag, a click and a blocked press.

The Windows 95 check uses QEMU 10.2.1, a Pentium CPU, 32 MiB RAM,
Cirrus VGA, no network and a disposable disk overlay. To repeat, copy
the executable via a data floppy, run it and follow the Division,
Addition and magnetic examples in the [guide](../README.md). Check
the printed lines and halt addresses, then exit to the desktop.
The PCI Cirrus adapter (`-vga cirrus`) ran at 640 × 480 with 16 colors.
The driver listed 1024 × 768 in high color but reverted to VGA on restart.
The ISA adapter (`-vga none -device isa-cirrus-vga`) ran at
[1024 × 768 with 256 colors](win95-1024.png) using the installed
Cirrus driver. Select that mode in the guest before launching the program.
The application leaves the desktop mode alone. At either palette depth
the desk and printer use solid white paper to avoid dither behind text.
Use **1** and scroll for captions hidden at VGA size. No guest image is included.

![Windows 95 after Division](win95.png)

![Windows 95 printer after recording and playback](win95-detail.png)

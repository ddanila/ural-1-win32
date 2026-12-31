# The Ural-1 operator’s desk

[![Console at 1024 × 768 in Wine](console.png)](desk.png)

Open the image for the 1920 × 1080 view. In the program, press **1**
to see the drawing at its design size. Pan with the arrow keys, use
**+** for finer detail and press **0** to fit both plates. [F1 help](help.png) follows the active window.

Press **F2** to inspect captions while keeping the whole console in view.
Here the lens shows the initial start and reset buttons.

![Magnified transport buttons](magnifier.png)

## Working beside the console

The [Operator workspace](operator.png) shows both transports and the
paper while the punched tape is paused. The [Research workspace](research.png)
keeps the debugger visible when a job prints. Select Trace for the
[register comparison](workspace-trace.png).

![Operator workspace with a paused transfer](operator.png)

Press **Ctrl+2** for Operator. Move the pointer off the desk for the
[register overview](detail.png). Compare the [current entry column](draft.png)
with the [signed number bank](signed.png) and the [pinned start and reset
buttons](pinned.png). The [View menu](menu.png)
shows help on the bottom line as you move through its commands.

The [resized tape window](resized.png) keeps both loops and their controls
in view. Open the printer with **Ctrl+P**, then [search for 3200](find.png)
with **Ctrl+F**. The [selected match](found.png) stays in place while
the machine continues printing.

The [recording indicator](recording.png) marks a write to magnetic
tape. The [playback example](playback.png) uses that recording
and leaves both results visible on the paper.

Open [Getting started](intro.png) for the controls used on a first run.
Compare an [English hover hint](hint.png), an [F7 branch explanation](step.png)
and the [engraved plate in About](about.png).

## Reading the drawings

The signal panel follows Smolnikov (1961), foldout II.7, scan M329.
Compare the groups of three lamp bezels, the two Greek indicators above
the clock and the split between activity and stop lamps. The clock has
a separate stopwatch dial. At small sizes it drops intermediate ticks
and numerals to keep the hands visible.

![Signal panel detail at design size](signals.png)

The desk follows foldout II.8, scan M330. The two banks retain the gap
for the sign keys. Above them, the nameplate carries the illustrated
year and serial number. The script and monogram use [DAC paths](../NOTICE.md).

![Nameplate and octal keyboard](keys.png)

The supply occupies the left end of the drawing. The address and
inspection switches are at the right. The meter arc, switch travel,
screws and button rims are drawn with GDI. A wider gap between some
captions and extra line breaks keep neighboring controls distinct.

![Supply and voltage selectors](supply.png)
![Address and inspection switches](switches.png)

The application stacks the two drawings at a common viewing scale.
The margins, stroke widths, paper tint, lens highlights and colors are
presentation choices. Fine lettering and fittings depend on zoom.
See the [control audit](design.md#console-audit) for the mapping to the emulator.

## Reading a run

The [control sample](controls.png) shows a held button and set switches.
These fixed-clock frames from the test renderer show Division during
execution and at halt. During execution, a faint lamp indicates that a
bit was on for only part of the display interval.

![Division running](running.png)
![Division stopped at 0016](halt.png)

## Around the console

| Task | Views |
| --- | --- |
| Type a command | [221345 before transfer](entry.png) · [Signed number](number.png) |
| Load and print | [Tape drives](drives.png) · [Printer](paper.png) |
| Try an example | [Library](library.png) · [Listing](listing.png) · [Guided Addition](guide.png) |
| Inspect execution | [Drum](debugger.png) · [Following the program counter](mapped.png) · [Trace](trace.png) · [Breakpoints](rules.png) |

With `E14-standard`, select an early Trace row and let the job finish.
The [expired selection](trace-expired.png) shows row 12,895, the oldest
of 4,096 retained instructions after 16,990 completed. Press Ctrl+F and
search for PC `2342` to find the final halt.

Search for `schetchik` in the [offline reference](reference.png) and
choose **Locate on console**. The [context menu](context.png) can copy
the whole counter. The [optional toolbar](toolbar.png) sits below the desk.

## Windows 95

In the library, open `square` and use Ctrl+G to [select line 250](win95-line.png).
Use Ctrl+F in the [drum](win95-find.png), then Shift+F10 to open
[actions for the selected word](win95-drum-menu.png). The
[trace menu](win95-trace-menu.png) links an executed instruction back
to its drum address. The [paper warning](win95-paper-warning.png)
shows the export choice on a 16-color desktop.

See [Operator](win95-operator.png) and [Research](win95-research.png)
on an English Windows 95 desktop with 256 colors. Compare the
[negative number draft](win95-signed.png) with the
[compact trace at 640 × 480](win95-compact.png).
Compare [seeking](win95-seek.png), [recording](win95-record.png) and
[playback](win95-read.png) on zone 0011. F8 advances one tact at a time.

Compare [keyboard entry at 640 × 480](win95-entry.png) with the
[magnifier at 1024 × 768](win95-magnifier.png). Both use the same
built-in lettering as the Wine views.

The [16-color printer](win95.png) shows plain and perforated
lines together. In the [tape window](win95-transfer.png), Division is paused
during punched input. The dark segment shows the completed fraction of
the current transfer.

The English Windows 95 guest at 1024 × 768 uses 256 colors. Open the
[printer](win95-print.png), [debugger](win95-debug.png) and
[verified Era run](win95-era.png) to inspect native controls.

![Windows 95 at 1024 × 768](win95-1024.png)

The same executable also runs at 640 × 480 with 16 colors.
[Go to page](win95-page.png) is open here after a search for `3200`.
The compact status bar keeps the stop reason, speed, address, sum and
elapsed time together. The smallest view omits several captions.

![Division and printer](win95.png)
![Clock and plate at actual size](win95-zoom.png)

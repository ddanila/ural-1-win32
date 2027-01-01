# Ural-1 for Windows

A native Windows 95 emulator with one working console drawn from Smolnikov’s
1961 foldouts. It runs the same [C core](third_party/dac-emulation) as
[Danila’s Archive of Computing](https://ddanila.github.io/dac/ural-1.html?console=book).
The executable contains the lettering, the drawing, six console programs and an offline software library.

## Download

[Latest release and checksums](https://github.com/ddanila/ural-1-win32/releases/latest)
· [Change history](CHANGELOG.md)

Extract **URAL1.ZIP** to a writable folder and run **URAL1.EXE**.
The standalone application needs no installer. **README.TXT** opens in
Windows 95 Notepad. **URAL1-DOCS.ZIP** contains this illustrated manual
and the technical notes. For a source build, clone the repository with
its submodule. The automatic GitHub source archives omit the shared core.

Windows 95 at 1024 × 768 is recommended. A 640 × 480 desktop with
16 colors works with a compact layout. Testing used Windows 95 under
QEMU and Wine. A physical 386 without an FPU remains untested.

**Open URAL1.EXE and press Shift+F5.** The machine starts powered with
Division mounted. The printer opens automatically and prints `320000000000`.
The machine halts at octal address `0016` after 19.820 seconds of machine time.

[![Console in Wine at 1024 × 768](docs/console.png)](docs/desk.png)

[Inspect the lettering, instruments, running lamps and Windows 95 views](docs/gallery.md)

For a brief tour, open **Help → [Getting started](docs/intro.png)**.
The first launch offers this in the status bar. Escape dismisses the hint.

## Arrange the workspace

Choose **View → Workspace** or press **Ctrl+1** for Console (the default),
**Ctrl+2** for Operator or **Ctrl+3** for Research.

| Layout | When to use it |
| --- | --- |
| Console | Use the full drawing area and open tools individually. |
| [Operator](docs/operator.png) | Watch tape travel and paper output alongside the console. |
| [Research](docs/research.png) | Inspect the drum, trace or breakpoints beside the console. Ctrl+P shows output on demand. |

Operator and Research need at least 1024 × 640 pixels of usable desktop
after the taskbar. Smaller desktops keep the windows floating. At
1024 × 768 the console uses the left 600 pixels. Use F2 for fine print.
Move windows independently or choose **Rearrange workspace** to tile
them again. Choose **Console** to restore the previous floating layout.
The application remembers the selected workspace on normal exit.

**View → Instrument detail** uses spare space below the drawing. It starts
on in Operator and Research. Press **0** for fit mode. The strip appears
when at least 140 vertical pixels remain. With the pointer off the desk,
it normally shows the accumulator and command lamps. Point at a lamp or
control to see it with nearby instruments. The strip frames related
controls together, including the two start and reset buttons, the selector
pair and the clock with its knobs. During [signed entry](docs/signed.png),
check the sign in the heading, the selected digits on the keys and the
outline around the active column. The strip also follows keyboard focus
and lesson cues.

Right-click a lamp or control and choose [Pin detail](docs/pinned.png)
to keep it in view. **Shift+F10** opens the menu for the focused control.
Right-click the strip to locate the item on the desk or unpin it. Operate
controls on the desk itself. The pin is shared across workspaces. Each
workspace remembers whether to show the strip.

## Operate the console

Hover over a register lamp to see its bit number, current bit and octal
register value. The mode lamps show their function and whether they are lit.
During a run, brightness averages activity across a frame. Stop with F6
to inspect a stable value.

Hover over a Russian control for an English hint, switch position or
pending entry. After a short pause, a [popup](docs/hint.png) explains
the control. Turn it off with **View → Control hints**. The status bar
still shows the immediate reading. Unavailable controls have lighter outlines. The status bar
explains the interlock. Click to operate, or use Tab, Shift+Tab and Space.
Dragging off a button before releasing cancels the press. F1 explains the active window or lesson.
Use Ctrl+Tab to jump between the two digit banks, side keys, power,
media interlocks, transport, address stops, print controls, transfer
switches, inspection switches, voltage selectors and clock.
Ctrl+Shift+Tab goes back one group. Escape clears keyboard focus or
acknowledges a persistent warning. Check the second status line for
suggested recovery steps after a stop.

At 1024 × 768 both plates fit together. Press **F2** and point at a
caption to [magnify it](docs/magnifier.png). Click through the magnifier
to operate the control. Press F2 again to hide it. The mouse wheel zooms
the whole drawing around the pointer on systems with wheel support. Use **1** and the arrow keys to
read the finest inscriptions. Zoom keeps the focused key or the center
of the current view in sight. **0** returns to the overview. At 640 × 480
some inscriptions only appear when zoomed in. Press **F1** for the [illustrated guide](docs/help.png). Search by English
name or transliteration. For example, enter `schetchik` for the eleven
command-counter lamps. [Search terms](docs/alias.png) can appear in any order. Try
`counter program` or `load punch`. Select a row and press **Alt+L** to locate it on
the console without operating it.

Right-click a lamp or control, or use **Shift+F10** on the keyboard
selection. The menu offers an explanation, a closer view and a related
window. **Copy octal register** takes the full register value at the
moment the menu opened, including leading zeroes.

| Key | Action |
| --- | --- |
| Shift+F5 | Initial start from the mounted punched tape |
| F5 / F6 | Run or resume / stop |
| F7 / F8 | Operator step / one machine tact, including during transfers |
| Ctrl+K / Ctrl+N | Type a command / signed number |
| F2 | Toggle the magnifier |
| Ctrl+R | Reset, abandoning any incomplete transfer |
| Ctrl+O / Ctrl+S | Open punched tape / save magnetic tape |
| Ctrl+Shift+O / Ctrl+Shift+S | Open / save a session |
| Ctrl+D | Open the debugger |
| Ctrl+P | Show printer paper |
| 0 / 1 | Fit window / actual size at 1800 × 1080 |
| + / − / arrows | Zoom / scroll |

### Type on the console

Stop the machine and finish any tape transfer first. On the operator
console, press **Ctrl+K**, type [`221345`](docs/entry.png) and press
**Enter**. Press **F7** once. The command counter should read `1345`.
For a signed number, press **Ctrl+N**, type `-000000000003` and press Enter.

Each draft starts blank. Fill the six command columns or twelve number
columns from left to right with octal digits. Blank columns count as zero,
so put the units digit in the last column. Use Left and Right or Tab and
Shift+Tab to move, Backspace or Delete to clear a digit and + or − to
set the number sign. Enter operates the bank and its transfer key.
Escape or moving focus away discards the draft.

During entry, **Ctrl+C** copies the draft with blank columns filled with
zeros. **Ctrl+V** [pastes](docs/draft.png) a single octal value, padding
short values on the left. Commands take up to six digits. Numbers take
up to twelve, an optional leading sign and an optional thirteenth digit
if it is a leading zero. Spaces may separate groups of three digits.
An invalid paste leaves the draft intact. Press **Enter** to transfer.

### Remembering the layout

On a normal exit, the application writes `URAL1.INI` beside the executable.
It remembers window positions and sizes, zoom and scroll, status bar
visibility, workspace, control hints, toolbar, animation, confirmations, printer following and debugger views. **View → Reset layout**
restores the original arrangement. Settings are optional on read-only media.
Copy the executable alone for a clean setup. A new launch still starts
with Division in Real time. Save a session to keep machine state.

**View → Toolbar** shows Run, Stop, Step, Printer, Drives, Debugger and
Help below the drawing. **View → Animations** toggles the lamp fade,
needle movement, paper advance and tape motion. **View → Mechanical sounds** adds
synthesized switches, relays, tape motion and printing. These illustrative
effects start off. Without a compatible audio device the machine runs
silently.

**Machine → Confirm destructive actions**
adds a Cancel-first prompt before drum erase, power loss and interrupting
a transfer. The toolbar and additional prompts start off.

**File → Recent files → Remember files** opts into saving up to six tape
and session paths in `URAL1.INI`. Files open only when selected. If a file is missing,
you can remove just that entry. Use **Clear history** or switch off
**Remember files** to remove the paths on normal exit.
Anyone with the INI can read those paths. Omit it when
sharing your copy.

**Machine** defaults to Real time. Slow separates steps for inspection.
Fast runs in batches. The status bar shows the stop reason, speed, PC,
command, accumulator and machine time as space permits. Highlight a menu
item to see its explanation on the second line.
The clock shows local time. Click its right knob to start, stop and clear
the stopwatch in turn. Its left knob clears it immediately.

For manual entry on a fresh machine, select `221345` in the six left
columns, click their lower side key and press F7. Check that PC reads
`1345`. The right bank enters a number. The upper side keys release the
digits. Drum erase requires latching both erase buttons for one second.
Click either again during that second to cancel.

To try the power sequence choose **Machine → Power off**, then switch on
Сеть and Накал. Wait for bias, then switch on Анод. The wait is 150 seconds
in Real time and five seconds in Slow or Fast. **Restore power** bypasses it.

## Debugging

Open **View → Debugger** with **Ctrl+D**. The debugger observes the same
machine as the console. Use F5 through F8 in either window. **Details**
shows arithmetic and transfer state and explains the selected opcode.
After F7, the second status line briefly describes the completed
instruction. Try [stepping 221345](docs/step.png) to see the branch
destination. Transfer progress, warnings and breakpoint messages take
priority. Register values, addresses and drum words are octal. A drum word can be
data, so its instruction column shows a possible interpretation. The
command register can differ from the raw word after modification or indexing.

[![Debugger at a breakpoint](docs/debugger.png)](docs/debugger.png)

### Find a word or instruction

Press **Ctrl+F** in Drum or Trace. **F3** finds the next match and
**Shift+F3** finds the previous one, wrapping at either end. Each view
remembers its own search. Searching leaves the machine running if it
was already running.

* In **Drum**, search for six octal digits, a pair of words such as
  `164204123456` starting at an even address, or a mnemonic with an
  optional operand such as `STORE 4204`. **Ctrl+Down** and **Ctrl+Up**
  move between words marked with a star.
* In **Trace**, search by PC, instruction word, mnemonic, write address
  or event. Try `print` after Division. Other events include `feed`,
  `stop`, `tape`, `punched`, `play`, `record`, `translation`, `execution`,
  `skip` and `retry`.
* Right-click a row or press **Shift+F10** with the list focused.
  [Drum actions](docs/win95-drum-menu.png) include copying individual
  fields, setting breakpoints and running to the row. From a
  [trace row](docs/win95-trace-menu.png), jump to the instruction
  or its first write in Drum. In Breakpoints, toggle or remove a rule
  or locate its first address.

### Watch Addition store its result

1. Choose **Programs → Addition** and press Shift+F5. Wait for the halt at
   `0021`. Open the debugger.
2. Enter `0204-0205`, click **Write**, then press F5. The debugger pauses
   after the store. The status identifies the instruction and write address.
3. Enter `4204` and click **Go** to inspect the full word beginning at
   `0204`. Its low half holds `3`. **Copy** takes the selected row.
   **Export** saves the entire drum as a research-compatible `.mem` file.
4. **Trace** shows the completed instructions. F5 finishes the calculation.
   **Breakpoints** lets you disable, remove or clear stops.

**Drum** marks the PC with `>`, execution stops with `B`, write stops
with `W` and changed cells with `*`. Underlines keep these markers
visible on a selected row. Click **Clear \*** to clear change
marks. Selecting a row turns off automatic following. **Follow PC**
returns to the current instruction. Enter a single address for **Execute**
or **Run to**. F9 toggles an execution breakpoint on the selected row.
**Write** accepts a single address or inclusive range. A write triggers
even if the value stays the same. Up to 128 rules can be stored. **Cancel
run** in Breakpoints disarms a temporary destination.

**Trace** retains the latest 4,096 completed instructions. Select an
instruction to compare its before and after registers directly below
the list. Highlighted digits changed during that instruction. Short
lines below each changed digit mark individual bits, most significant
first. In the [compact view](docs/workspace-trace.png), the row pairs
the instruction with its event. Read the start and duration in milliseconds
below the grouped registers. F and Flags use the same change markers.
Switch tabs or resize the window to continue inspecting the selected
instruction. If the ring overwrites it, selection moves to the oldest
remaining instruction and the footer reports that the selection expired. Choose **Follow** to return to the newest entry.
The detail area also reports writes, device events and stops. Each register
group gives S, R, F and hexadecimal flag bits. **Export** saves the retained
rows. **Record to file** starts a new continuous text log from the next
completed instruction. Choose **Stop recording** to close it. The status
reports overwritten rows and recording errors.

### Follow the Era translator

Open **Programs → Software library**, search for `era-demo` and choose
**Debug**. The job starts paused before the first tact. In Drum, set
an execution breakpoint at `0020` and press F5. Open **Listing** and press
F7 to follow the highlighted instructions. Use F8 during group transfers.
Select a mapped line and click **Toggle breakpoint** to stop at its runtime
address. The listing follows the transition from translator to program.
An unmapped or changed word clears the highlight. F5 continues the job.
Return to console restores the operator's trace and breakpoints.

[![Following the translator](docs/mapped.png)](docs/mapped.png)

## Saving a session

Stop with **F6**. **Ctrl+Shift+S** asks for a filename the first time
and updates the same file thereafter. Choose **File → Save session as**
to work in a new copy. **Ctrl+Shift+O** opens a saved session.
The title shows the filename and a star for changes. When replacing
or closing a changed, named session you can save, discard or cancel.
An unnamed console can still close without a session prompt.

To transfer your work, copy the resulting
`.u1s` file to another machine running this version and choose **File →
Open session**. The machine returns stopped. F5 continues execution.

A session includes mounted media, unsaved recordings, unfinished transfers,
paper, switches, stopwatch, speed and debugger stops. The first magnetic
save after restoration asks for a destination. Saving a session leaves
the magnetic recording marked unsaved. Export any trace history you want
to keep before opening another session. Session files are for the operator
console. Return from a guided example first.

**Machine → Warn before discarding printer output** starts off.
Turn it on to get an [export prompt](docs/win95-paper-warning.png)
before losing unsaved paper, including when restarting or leaving an
example. Saving all paper as text or saving a session covers the output
so far. Printing another line makes the roll eligible for a warning again.

## Guided examples

A double outline and pointer mark the suggested key during an example.
When zoomed in, choose **View → [Show recommended control](docs/recommended.png)** to bring it
into view without operating it.

Choose **Programs → Tutorials → Addition**. Load the tape with Shift+F5.
At the first halt, press F7 five times. Follow the highlighted controls,
then set inspection switches 12, 8 and 3 to read the sum at `4204`.
**Next lesson** opens Loop. Step through its first pass and press F5
to finish. The printer shows octal `17`, or 15 in decimal.

[![Addition tutorial](docs/guide.png)](docs/guide.png)

Open **Programs → Software library** to search 105 cases by title, ID,
source, category or variant. **Ctrl+F** selects the search text. Every
word must match, even if the words appear in different fields. **Clear**
removes the text filter. Returning from a run keeps the selection and
scroll position. Filter by category or check **Available to run** for
the 16 programs marked **[Run]**. The other 89 **[Ref]** entries describe research
runs. Their replay commands belong to the separate research project.

[![Software library](docs/library.png)](docs/library.png)

* Press Enter on a runnable entry to start in Fast mode. Try `lib-sqrt`
  for a short calculation or `era-demo` to watch translation and execution.
  F6 pauses, F5 resumes and **Machine** changes speed.
* **Listing** shows transliterated text. Copy takes the selection or the
  current page. Ctrl+C does the same. Export UTF-8 saves the entire original listing.
  **Ctrl+F** searches the transliterated source across pages. Use **F3**
  or **Shift+F3** to repeat. **Ctrl+G** jumps to a source line counting
  from 1, excluding the page headings. Try [line 250 of square](docs/win95-line.png).
  Manual navigation pauses **Follow PC**. Check it again to resume.
* **Verified** means the run matched the recorded C reference. The library
  identifies the three cases where the research models disagree, including
  the runnable `lib-sincos`. Ctrl+P shows the example’s own paper.
* Stop your machine and finish pending transfers before entering a guide.
  **Cancel** interrupts a job. **Restart** begins again. **Return to console**
  restores the original machine, tapes, paper, speed and stopwatch.
  Closing the main window during an example also returns to the console.

## Console programs

Choose a program while stopped with no transfer in progress. This prepares
a fresh powered machine, retaining magnetic media and the paper roll.
Press Shift+F5 after each selection.

| Program | What to try |
| --- | --- |
| Division | Compare the output with the example above |
| Addition | At `0021`, press F7 twice to see 1 and 3. F5 finishes at `0026`. Inspect bits 12, 8 and 3 together to see 3 on the control lamps |
| Loop | Press F5 after loading. The result is octal `17` at `0032` |
| Film demonstration | Watch the lamps, then press F6 to stop |
| Magnetic recording | First choose **File → New blank magnetic tape**. After the halt at `0033`, press Ctrl+S and save a .umt file |
| Magnetic playback | Open the saved file with **File → Open magnetic tape**. Look for `320000000000` and a halt at `0030` |

## Tapes and paper

[View → Tape drives](docs/drives.png) shows each tape, its protection
state and transfer progress. Drag a corner to [resize the window](docs/resized.png).
The rollers and tape paths grow as you increase the window height.
The floating layout remembers its size. An empty drive shows bare rollers.
A blank mounted magnetic tape shows a loop with zero recorded zones.
The two loop drawings are schematic.
Watch the rollers and direction arrow during a transfer. The head shows
`READ` for input, `REC` for recording or `>>` while seeking. Two bars
mean paused. The bar shows
transferred drum halves. A padlock indicates write protection. The small holes and hatching distinguish the two media and do
not encode tape contents. On narrow displays `*MT` in the main status
bar indicates an unsaved magnetic recording. Use File or the drive buttons to load, rewind or
eject. Finish or reset an active transfer before changing media. Opening a
punched tape mounts it without clearing the drum. Magnetic files open
protected. Toggle **File → Write protection** to allow recording.
Save As writes a new copy. Replacing, ejecting or closing with unsaved
recordings offers Save, Discard or Cancel.

The [examples](decks) use DAC punched tape text (.upt). Magnetic text
(.umt) starts each zone with a line like `zone 0011`, followed by one
six- or twelve-digit octal value per line. Files may be up to 4 MiB.
Saving preserves data and representable cell counts. Unused trailing
cells after a shorter overwrite and input comments have no saved representation.

When the printer is hidden or minimized, **Printer +N** counts new
lines in the console status bar. Click the count or press **Ctrl+P**.
In the printer, use **Ctrl+F** to [find text](docs/find.png), **F3** to
find the next match or **Shift+F3** to search backwards. Search ignores
case, stays within a line and wraps once through the output present when
you started searching. **Esc** cancels a search in progress. A match
selects the text and pauses following. **Ctrl+G** jumps to a page by
number, starting at 1.

The [printer](docs/paper.png) shows 256 lines per page. The left arrow follows
the last printed or fed line. Three bars in the right margin mark a
[perforated line](docs/win95.png). The margin holes and fold
marks are decorative and never enter copied or exported text. Its footer
shows the current page, counter and whether the view follows new output. Use
Previous and Next to read older pages. Selecting text pauses following,
so new lines cannot move the selection when a page fills. The footer
counts new lines while paused.
Choose Follow output or View → Last page to return to live printing. Copy takes the selection or current page.
**Save all as text** exports every page. Tear off clears the roll after
confirmation. The default **No** keeps every page. Closing the printer hides it. Exiting the application
discards the paper. Save any wanted output first.

The desk’s I and II switches enable command listings and result tracing.
Machine options include group counting, decimal printer and perforation.
For decimal output also enable the desk decimal switch. `[P]` identifies
perforated print events on the page and in exports. These events carry
no separate punched tape image.

See the [implementation and Windows 95 test notes](docs/design.md).

## Build on Linux x86-64

Install Git, GNU Make, Python 3, curl, unzip and coreutils. From the repository root,
run these in order.

```sh
make bootstrap
make
```

The bootstrap initializes the pinned core submodule and downloads a pinned copy of Open Watcom 2 from the public
8080-cosim archive, checks its SHA-256 and unpacks it under `build/watcom`.
For an existing installation of the same August 20, 2026 Linux x64 build,
set `WATCOM` to its absolute path and run `git submodule update --init` instead.

The only application file to copy is **build/URAL1.EXE**. Run it locally
with `make run` under Wine32. `make clean` removes the entire build directory,
including the downloaded tools and test prefix.

## Package a release

Set the release number in `VERSION` before building. Run `make dist`
to create and verify `URAL1.ZIP`, `URAL1-DOCS.ZIP` and `SHA256SUMS`
in `build/dist/`. To verify downloads on Linux, put all three files in
one directory and run `sha256sum -c SHA256SUMS` there.

## Verification

`make check` needs a C11 compiler, GNU objdump, Bash, Wine32, Xvfb, xauth, xdotool,
ImageMagick (import) and Python Pillow. It uses a dedicated Wine prefix,
checks the release archives and version resources, compares core traces, tests operator actions and GDI resources, checks the PE imports and exercises the application
at 640 × 480, 800 × 600, 1024 × 768, 1280 × 960 and 1920 × 1080. Screenshots go in `build/`.

## Credits

The application and drawings use the [MIT license](LICENSE).
See [NOTICE.md](NOTICE.md) for the DAC nameplate, illustration sources, compiler credit and the book listings and media excluded from MIT.

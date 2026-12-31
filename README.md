# Ural-1 for Windows

A native Windows 95 emulator with one working console drawn from Smolnikov’s
1961 foldouts. It runs the same [C core](third_party/dac-emulation) as
[Danila’s Archive of Computing](https://ddanila.github.io/dac/ural-1.html?console=book).
The executable contains the lettering, the drawing, six console programs and an offline software library.

**Open URAL1.EXE and press Shift+F5.** The machine starts powered with
Division mounted. The printer opens automatically and prints `320000000000`.
The machine halts at octal address `0016` after 19.820 seconds of machine time.

[![Console in Wine at 1024 × 768](docs/console.png)](docs/desk.png)

## Operate the console

Hover over a register lamp to see its bit number, current bit and octal
register value. The mode lamps show their function and whether they are lit.
During a run, brightness averages activity across a frame. Stop with F6
to inspect a stable value.

Hover over a Russian control for an English hint, switch position or
pending entry. Unavailable controls have lighter outlines. The status bar
explains the interlock. Click to operate, or use Tab, Shift+Tab and Space.
Dragging off a button before releasing cancels the press. F1 opens the
operating instructions.

At 1024 × 768 both plates fit together. Use **1** and the arrow keys to
read the finest inscriptions. **0** returns to the overview.

| Key | Action |
| --- | --- |
| Shift+F5 | Initial start from the mounted punched tape |
| F5 / F6 | Run or resume / stop |
| F7 / F8 | Operator step / one machine tact, including during transfers |
| Ctrl+R | Reset, abandoning any incomplete transfer |
| Ctrl+O / Ctrl+S | Open punched tape / save magnetic tape |
| Ctrl+P | Show printer paper |
| 0 / 1 | Fit window / actual size at 1800 × 1080 |
| + / − / arrows | Zoom / scroll |

**Machine** defaults to Real time. Slow separates steps for inspection.
Fast runs in batches. The status bar shows machine time in every mode.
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

## Guided examples

Choose **Programs → Tutorials → Addition**. Load the tape with Shift+F5.
At the first halt, press F7 five times. Follow the highlighted controls,
then set inspection switches 12, 8 and 3 to read the sum at `4204`.
**Next lesson** opens Loop. Step through its first pass and press F5
to finish. The printer shows octal `17`, or 15 in decimal.

[![Addition tutorial](docs/guide.png)](docs/guide.png)

Open **Programs → Software library** to search 105 cases by title, ID,
source or variant. Filter by category or check **Available to run** for
the 16 programs marked **>**. The other 89 entries describe research
runs. Their replay commands belong to the separate research project.

[![Software library](docs/library.png)](docs/library.png)

* Press Enter on a runnable entry to start in Fast mode. Try `lib-sqrt`
  for a short calculation or `era-demo` to watch translation and execution.
  F6 pauses, F5 resumes and **Machine** changes speed.
* **Listing** shows transliterated text. Copy takes the selection or the
  current page. Export UTF-8 saves the entire original listing.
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
state and transfer progress. On narrow displays `*MT` in the main status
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

The [printer](docs/paper.png) shows 256 lines per page. Its footer
shows the current page, counter and whether the view follows new output. Use its View menu to navigate or
resume following new output. Copy takes the selection or current page.
**Save all as text** exports every page. Tear off clears the roll after
confirmation. Closing the printer hides it. Exiting the application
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

## Verification

`make check` needs a C11 compiler, GNU objdump, Bash, Wine32, Xvfb, xauth, xdotool,
ImageMagick (import) and Python Pillow. It uses a dedicated Wine prefix,
compares core traces, tests operator actions and GDI resources, checks the PE imports and exercises the application
on two virtual desktops. Screenshots go in `build/`.

## Credits

The application and drawings use the [MIT license](LICENSE).
See [NOTICE.md](NOTICE.md) for the DAC nameplate, illustration sources, compiler credit and the book listings and media excluded from MIT.

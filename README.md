# Ural-1 for Windows

A native Win32 preview of the Ural-1 signal panel and operator's desk, drawn from
Smolnikov's 1961 foldouts. The console is a static illustration. Its keys and
switches do not operate an emulator yet.

[![The demonstration at 1024 × 768 in Wine](docs/console.png)](docs/desk.png)

Open `URAL1.EXE` directly. No installer, external fonts or data files are
needed. The application opens maximized with the lamps off. Use the View
menu or these keys.

| Key | Action |
| --- | --- |
| D | Toggle an illustrative pattern of lamps, pressed keys and switches |
| 0 | Fit the whole drawing in the window |
| 1 | Show the drawing at 1800 × 1080 |
| + / − | Zoom in or out in 25% steps |
| Arrow keys | Scroll the enlarged drawing |

`URAL1.EXE /demo` starts with the demonstration visible. At 1024 × 768
the smallest inscriptions are very small. Use **1** to inspect them.
On narrower displays the drawing omits captions that cannot fit.
[View the full HD drawing](docs/desk.png) or read the
[design and test notes](docs/design.md).

## Build on Linux x86-64

Install GNU Make, Python 3, curl, unzip and coreutils. From the repository root,
run these in order.

```sh
make bootstrap
make
```

The bootstrap downloads a pinned copy of Open Watcom 2 from the public
8080-cosim archive, checks its SHA-256 and unpacks it under `build/watcom`.
For an existing installation of the same August 20, 2026 Linux x64 build,
set `WATCOM` to its absolute path and skip the bootstrap.

The only application file to copy is **build/URAL1.EXE**. Run it locally
with `make run` under Wine32. `make clean` removes the entire build directory,
including the downloaded tools and test prefix.

## Verification

`make check` needs GNU objdump, Bash, Wine32, Xvfb, xauth, xdotool,
ImageMagick (import) and Python Pillow. It uses a dedicated Wine prefix,
runs the GDI resource test, checks the PE imports and exercises the application
on two virtual desktops. Screenshots go in `build/`.

## Credits

The drawing, icon and lettering are original work under the [MIT license](LICENSE).
See [NOTICE.md](NOTICE.md) for the illustration sources and compiler credit.
For a working web emulator, visit [Ural-1 at Danila's Archive of Computing](https://ddanila.github.io/dac/ural-1.html?console=book).

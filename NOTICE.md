# Sources

The reference is Smolnikov, *Programming the Ural*, 1961, unpaginated
foldouts following the numbered text. Figure II.7, «Панель сигнализации»,
is scan M329. Figure II.8, «Пульт управления», is scan M330. The 1957 date
and serial number 009 belong to the illustrated plate.

The local copy of `Smolnikov_programmirovanie_ural.djvu` was checked
against the [research project's source register](https://github.com/ddanila/ural-1/blob/main/reference/SHA256SUMS).
Its SHA-256 is `60cb3ea63589cca1e14b4b9e6f2440a8aa3df8e1dd16f6d74d060355a8d89bb9`.
The original book, scans and OCR are outside this repository's license.
No copies of the scans or OCR are distributed.

The [DAC book schematic](https://github.com/ddanila/dac/tree/8ff43440f5de299737735fcea556f20f6a785851/src/ural)
by Danila Sukharev provided a secondary reference for labels and grouping.

[Open Watcom 2](https://github.com/open-watcom/open-watcom-v2) supplies
the compiler, linker, resource compiler, headers and runtime. The optional
bootstrap fetches the original binary distribution with its own license.
Windows and Wine retain their own licenses. The screenshots document the
application running in those environments.

The pixel and stroke alphabets in `src/lettering.txt` and the lamp icon
in `src/icon.py` are original artwork for this application under the MIT license.

## Emulator and software

The shared [DAC C core](https://github.com/ddanila/dac-emulation/tree/f4c6bb85/machines/ural1)
is © 2026 Danila Sukharev, MIT. The six [DAC decks](https://github.com/ddanila/dac/tree/8ff43440f5de299737735fcea556f20f6a785851/public/ural-1)
are editorial reconstructions by Danila Sukharev from the
[Ural-1 research project](https://github.com/ddanila/ural-1).
The seven initial input words in the visitor deck come from Zhdanyuk,
*Control panel manual*, pp. 17–19 (Z18–20). Those words are **outside
the MIT license**, including when embedded in the executable. The other
input includes substitute data. The film demonstration reconstructs
lamp observations. No original tape, film or photograph is distributed.
See the [DAC credits](https://github.com/ddanila/dac/blob/8ff43440f5de299737735fcea556f20f6a785851/NOTICE.md).

## Nameplate

The two paths in `src/plate.paths` are the «Урал» script and САМ
monogram from [DAC’s original vector drawing](https://github.com/ddanila/dac/blob/8ff43440f5de299737735fcea556f20f6a785851/src/ural/plate.js),
© 2026 Danila Sukharev, MIT. The Windows renderer adapts their proportions
to the foldout and keeps its 1957 date and № 009. The original photograph
is not included.

## Software library and tutorials

The [DAC bundles](https://github.com/ddanila/dac/tree/8ff43440f5de299737735fcea556f20f6a785851/public/ural-1/software)
and [tutorials](https://github.com/ddanila/dac/blob/8ff43440f5de299737735fcea556f20f6a785851/src/ural/guides.js)
are by Danila Sukharev. The reference images and recordings derive from
[Ural-1 research](https://github.com/ddanila/ural-1/blob/1bc6b44c44805c9518db2eeb2fecba1b8be13da1/NOTICE.md).
Smolnikov’s printed listings, including ПФК and the standard routines,
and media containing them are **outside the MIT license**, including
corrected editions, embedded copies and exports. The [scan catalogue](https://github.com/ddanila/ural-1/blob/1bc6b44/library/catalogue.csv)
identifies the sources. Эра and the Chapter VII programs are algorithmic
reconstructions with modern datasets.

## Debugger

English opcode names, descriptions and operand types come from the
[Ural-1 instruction reference](https://github.com/ddanila/ural-1/blob/1bc6b44/isa/instructions.json)
by LLM and Danila Sukharev, 2026, MIT. Its source fields identify the book
references. The address mappings and shared Era translator listing derive
from the same [research revision](https://github.com/ddanila/ural-1/tree/1bc6b44/tools).
The exclusions for printed listings and media apply to debugger exports
and saved sessions as well.

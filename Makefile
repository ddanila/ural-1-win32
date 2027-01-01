export WATCOM ?= $(CURDIR)/build/watcom
export PATH := $(WATCOM)/binl64:$(PATH)
export INCLUDE := $(WATCOM)/h:$(WATCOM)/h/nt
CORE = third_party/dac-emulation/machines/ural1
FLAGS = -q -bt=nt -3r -fpc -os -w4 -we -za99 -i=$(CORE)
COMMON = build/sound.obj build/views.obj build/cpu.obj build/session.obj build/media.obj build/printer.obj build/decks.obj build/debug.obj build/snapshot.obj build/catalog.obj build/example.obj
EXE = build/URAL1.EXE
.PHONY: all clean check run bootstrap dist
all: $(EXE)
bootstrap:
	git submodule update --init third_party/dac-emulation
	sh tools/watcom.sh

build:
	mkdir -p $@

build/%.obj: src/%.c src/console.h src/session.h src/library.h src/debug.h $(CORE)/ural1.h | build
	wcc386 $(FLAGS) -fo=$@ -fr=build/$*.err $<

build/lamp.ico: src/icon.py | build
	python3 $<

build/version.h: VERSION tools/version.py | build
	python3 tools/version.py

build/app.res: src/app.rc build/lamp.ico build/version.h
	wrc -q -r -bt=nt -fo=$@ $<

build/cpu.obj: $(CORE)/ural1.c $(CORE)/ural1.h | build
	wcc386 $(FLAGS) -fo=$@ -fr=build/cpu.err $<

build/decks.c: src/embed.py $(wildcard decks/*.upt) | build
	python3 src/embed.py

build/decks.obj: build/decks.c
	wcc386 $(FLAGS) -fo=$@ -fr=build/decks.err $<

$(EXE): build/reference.obj build/inspector.obj build/library.obj build/main.obj build/draw.obj $(COMMON) build/app.res
	wlink system nt_win option quiet,stack=262144,resource=build/app.res name $@ $(addprefix file ,$(filter %.obj,$^))

run: all
	wine32 $(EXE)

dist: all
	python3 tools/dist.py
	python3 tests/dist.py

check: dist build/effects.exe build/inspect.exe build/jobs.exe build/stress.exe build/operator.exe build/compare.exe build/reference
	python3 tests/check.py $(EXE)
	bash tests/smoke.sh

clean:
	rm -rf build

build/stress.exe: build/reference.obj build/inspector.obj src/library.c tests/resources.c tests/fixtures.c $(COMMON) src/draw.c src/main.c src/console.h src/session.h src/library.h src/debug.h $(CORE)/ural1.h | build
	wcc386 $(FLAGS) -fo=build/stress.obj -fr=build/stress.err tests/resources.c
	wlink system nt_win option quiet,stack=262144 name $@ file build/stress.obj file build/reference.obj file build/inspector.obj $(addprefix file ,$(COMMON))

build/operator.exe: tests/operator.c $(COMMON) src/session.h src/console.h
	wcc386 $(FLAGS) -fo=build/operator.obj -fr=build/operator.err $<
	wlink system nt option quiet,stack=262144 name $@ file build/operator.obj $(addprefix file ,$(COMMON))

build/compare.exe: tests/compare.c build/cpu.obj
	wcc386 $(FLAGS) -fo=build/compare.obj -fr=build/compare.err $<
	wlink system nt option quiet,stack=262144 name $@ file build/compare.obj file build/cpu.obj

build/reference: tests/compare.c $(CORE)/ural1.c $(CORE)/ural1.h | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -I$(CORE) $(filter %.c,$^) -o $@

build/plate.h: src/plate.py src/plate.paths | build
	python3 src/plate.py

build/draw.obj build/stress.exe: build/plate.h

build/catalog.c: tools/software.py $(wildcard software/*.json) software/SHA256SUMS | build
	python3 tools/software.py

build/catalog.obj: build/catalog.c src/debug.h src/library.h src/session.h
	wcc386 $(FLAGS) -fo=$@ -fr=build/catalog.err $<

build/jobs.exe: tests/jobs.c $(COMMON) src/library.h
	wcc386 $(FLAGS) -fo=build/jobs.obj -fr=build/jobs.err $<
	wlink system nt option quiet,stack=262144 name $@ file build/jobs.obj $(addprefix file ,$(COMMON))

build/inspect.exe: tests/debug.c $(COMMON) src/debug.h
	wcc386 $(FLAGS) -fo=build/inspect.obj -fr=build/inspect.err $<
	wlink system nt option quiet,stack=262144 name $@ file build/inspect.obj $(addprefix file ,$(COMMON))

build/lettering.h: src/lettering.py src/lettering.txt | build
	python3 src/lettering.py

build/draw.obj build/stress.exe: build/lettering.h

build/effects.exe: tests/effects.c src/sound.c src/session.h src/console.h $(CORE)/ural1.h | build
	wcc386 $(FLAGS) -fo=build/effects.obj -fr=build/effects.err $<
	wlink system nt option quiet,stack=262144 name $@ file build/effects.obj

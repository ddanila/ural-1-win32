export WATCOM ?= $(CURDIR)/build/watcom
export PATH := $(WATCOM)/binl64:$(PATH)
export INCLUDE := $(WATCOM)/h:$(WATCOM)/h/nt
EXE = build/URAL1.EXE
.PHONY: all clean check run bootstrap
all: $(EXE)
bootstrap:
	sh tools/watcom.sh

build:
	mkdir -p $@

build/%.obj: src/%.c src/console.h | build
	wcc386 -q -bt=nt -3r -fpc -os -w4 -we -fo=$@ -fr=build/$*.err $<

build/lamp.ico: src/icon.py | build
	python3 $<

build/app.res: src/app.rc build/lamp.ico
	wrc -q -r -bt=nt -fo=$@ $<

$(EXE): build/main.obj build/draw.obj build/app.res
	wlink system nt_win option quiet,stack=65536,resource=build/app.res name $@ file build/main.obj,build/draw.obj

run: all
	wine32 $(EXE)

check: all build/stress.exe
	python3 tests/check.py $(EXE)
	bash tests/smoke.sh

clean:
	rm -rf build

build/stress.exe: tests/resources.c src/draw.c src/main.c src/console.h | build
	wcc386 -q -bt=nt -3r -fpc -os -w4 -we -fo=build/stress.obj -fr=build/stress.err tests/resources.c
	wlink system nt_win option quiet,stack=65536 name $@ file build/stress.obj

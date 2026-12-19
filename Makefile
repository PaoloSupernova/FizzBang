# SPDX-License-Identifier: GPL-3.0-only
# FizzBang's host builds: the engine's offline renderer and its tests. The firmware, the host simulator and the
# browser emulator build through fm1-base (./build.sh).
#   make            the renderer and the tests
#   make test       unit tests (engine, sequencer, format, scratch, store layout), the loader fuzzer, the golden hashes
#   make sim        the app in fm1-base's host simulator: its test scripts (app/tests) and random input
#   make sim-sanitize   the same under the sanitisers
#   make libfuzz    the loader under libFuzzer for FUZZ_SECS seconds (clang and its sanitiser runtimes)
#   make sanitize   the same under AddressSanitizer and UndefinedBehaviorSanitizer
#   make golden     rewrite tests/golden/engine.txt (after a deliberate change to the sound)
#   make wav        every scene as a WAV file in build/wav
#   make companion-test   the projects as files, through fm1-base's companion services on the simulator
#   make wasm-golden      the golden hashes with the engine as WebAssembly (Emscripten and Node)
#   make emu-test         the browser emulator in headless Chrome (Emscripten, Node, Playwright)
#   make kits       the factory kits from kits/*.kit into app/engine/fzb_kits_data.h (make test checks it)
#   make kit-audit  each factory sound measured, each demo's loudness (numpy)
#   make kit-wavs   each demo song as a WAV in build/kits
#   make shots      the manual's screen pictures and diagrams, and docs/img/screen.png
#   make site       a preview of the site in build/site (Emscripten)
CC ?= cc
OUT := build/host
ENGINE := $(wildcard app/engine/*.c)
CFLAGS_COMMON := -std=c99 -ffp-contract=off -Wall -Wextra -Wpedantic -Wdouble-promotion -Wfloat-conversion \
                 -Iapp/engine -Ibase/include -Ihost
CFLAGS ?= -O2
ENGINE_STRICT := -Werror -Wconversion -Wno-sign-conversion

TESTS := engine_test seq_test format_test scratch_test store_test kits_test fuzz_format
all: $(OUT)/fzb_render $(OUT)/fzb_tool $(addprefix $(OUT)/,$(TESTS))

$(OUT)/engine.a: $(ENGINE) app/engine/*.h | $(OUT)
	rm -f $(OUT)/eng_*.o
	for f in $(ENGINE); do $(CC) $(CFLAGS) $(CFLAGS_COMMON) $(ENGINE_STRICT) -c $$f -o $(OUT)/eng_$$(basename $$f .c).o || exit 1; done
	ar rcs $@ $(OUT)/eng_*.o

$(OUT)/fzb_render: host/fzb_render.c host/scenes.c host/scenes.h $(OUT)/engine.a
	$(CC) $(CFLAGS) $(CFLAGS_COMMON) -o $@ host/fzb_render.c host/scenes.c $(OUT)/engine.a -lm

$(OUT)/engine_test: tests/engine_test.c host/scenes.c host/scenes.h $(OUT)/engine.a
	$(CC) $(CFLAGS) $(CFLAGS_COMMON) -o $@ tests/engine_test.c host/scenes.c $(OUT)/engine.a -lm

# fm1-base's store (base/device/storage.c, unchanged) with FizzBang's layout (app/app.h): its warnings are not ours
$(OUT)/store_test: tests/store_test.c tests/project_check.h app/app.h $(OUT)/engine.a
	$(CC) $(CFLAGS) -std=c99 -ffp-contract=off -Iapp -Iapp/engine -Ibase/include -Itests -w -o $@ $< $(OUT)/engine.a -lm

$(OUT)/%_test: tests/%_test.c tests/project_check.h $(OUT)/engine.a
	$(CC) $(CFLAGS) $(CFLAGS_COMMON) -Itests -Wno-unused-function -o $@ $< $(OUT)/engine.a -lm

$(OUT)/fzb_tool: tests/fzb_tool.c tests/project_check.h $(OUT)/engine.a
	$(CC) $(CFLAGS) $(CFLAGS_COMMON) -Itests -Wno-unused-function -o $@ $< $(OUT)/engine.a -lm

$(OUT)/fuzz_format: tests/fuzz_format.c tests/project_check.h $(OUT)/engine.a
	$(CC) $(CFLAGS) $(CFLAGS_COMMON) -Itests -Wno-unused-function -o $@ $< $(OUT)/engine.a -lm

$(OUT):
	mkdir -p $(OUT)

FUZZ ?= 20000
FUZZ_SECS ?= 300
test: all
	python3 tools/gen_kits.py --check
	$(OUT)/engine_test
	$(OUT)/seq_test
	$(OUT)/format_test
	$(OUT)/scratch_test
	$(OUT)/store_test
	$(OUT)/kits_test
	$(OUT)/fuzz_format $(FUZZ)
	$(OUT)/fzb_render --check tests/golden/engine.txt

golden: $(OUT)/fzb_render
	$(OUT)/fzb_render --write tests/golden/engine.txt

# the app in fm1-base's host simulator: its scripts, then a long run of random input (tests/monkey.py)
SIM_SCRIPTS := smoke data ui files backup kits
SIM_RUN = mkdir -p build/sim && python3 tests/monkey.py build/sim/monkey.txt && \
	python3 tests/make_files.py $(OUT)/fzb_tool build/sim && \
	for s in $(SIM_SCRIPTS); do app/build/host/fizzbang_host app/tests/$$s.txt build/sim || exit 1; done && \
	app/build/host/fizzbang_host build/sim/monkey.txt build/sim
sim: $(OUT)/fzb_tool
	./build.sh --host
	$(SIM_RUN)

# the same under the sanitisers; the plain simulator is built again after
sim-sanitize: $(OUT)/fzb_tool
	CC=$(CURDIR)/tests/cc-sanitize.sh ./build.sh --host
	ASAN_OPTIONS=detect_leaks=0 $(SIM_RUN)
	ASAN_OPTIONS=detect_leaks=0 python3 tests/companion_test.py app/build/host/fizzbang_host $(OUT)/fzb_tool
	./build.sh --host

# the projects as files through fm1-base's companion services, as a computer sends them (tests/companion_test.py)
companion-test: $(OUT)/fzb_tool
	./build.sh --host
	python3 tests/companion_test.py app/build/host/fizzbang_host $(OUT)/fzb_tool

# the browser emulator in headless Chrome (Playwright): FizzBang's panel, its .fzb round trip and WAV export, the WAV
# the same bytes as the host's render (tests/emu_test.py). Needs Emscripten (./build.sh --web).
emu-test: $(OUT)/fzb_tool
	./build.sh --web
	mkdir -p build/sim && $(OUT)/fzb_tool groove build/sim/groove.fzb
	python3 tests/emu_test.py app/build/emu build/sim/groove.fzb $(OUT)/fzb_tool build/sim/emu.png

# the golden hashes from the engine compiled to WebAssembly as the browser emulator compiles it (Emscripten), run by
# Node (tests/wasi_run.mjs): the browser plays the same numbers as the FM-1's build
EMCC ?= emcc
wasm-golden:
	mkdir -p build/wasm
	$(EMCC) -O2 -ffp-contract=off -std=c99 -Iapp/engine -Ibase/include -Ihost -sSTANDALONE_WASM \
		-sINITIAL_MEMORY=67108864 -sSTACK_SIZE=1048576 -o build/wasm/fzb_render.wasm host/fzb_render.c host/scenes.c $(ENGINE)
	node tests/wasi_run.mjs build/wasm/fzb_render.wasm > build/wasm/hashes.txt
	awk 'NR==FNR { if ($$1 !~ /^#/) want[$$1] = $$2; next } { n++; if (want[$$1] != $$2) { bad++; print "differs:", $$1 } } \
		END { print "wasm golden: " n " scenes, " bad + 0 " differ"; exit (bad > 0 || n == 0) }' tests/golden/engine.txt build/wasm/hashes.txt

# the manual's pictures of the screen and the release's screenshot (app/docs/shots.txt), its diagrams
# (tools/draw_panel.py), and a preview of the site in build/site (tools/site.py; the emulator built first)
shots:
	./build.sh --host
	app/build/host/fizzbang_host app/docs/shots.txt app/docs/img
	mv app/docs/img/screen.png docs/img/screen.png && rm -f app/docs/img/midi_out.txt
	python3 tools/draw_panel.py app/docs/img
site:
	./build.sh --web
	python3 tools/site.py build/site

# the factory kits: kits/*.kit into app/engine/fzb_kits_data.h; each sound measured; each demo rendered as a WAV
kits:
	python3 tools/gen_kits.py
kit-audit: $(OUT)/fzb_tool
	python3 tools/kit_audit.py $(OUT)/fzb_tool
	python3 tools/kit_audit.py $(OUT)/fzb_tool --demos
kit-wavs: $(OUT)/fzb_tool
	mkdir -p build/kits
	for k in 1 2 3 4 5 6 7 8; do $(OUT)/fzb_tool kit-demo $$k song build/kits/demo$$k.wav || exit 1; done

# a libFuzzer build of the loader fuzzer (clang with its sanitiser runtimes), for CI or a longer local run
libfuzz:
	mkdir -p build/libfuzz/corpus
	cp tests/golden/reference_v1.fzb build/libfuzz/corpus/
	clang -std=c99 -O1 -g -ffp-contract=off -fsanitize=fuzzer,address,undefined -fno-sanitize=shift-base -DFZB_LIBFUZZER \
	    -Iapp/engine -Ibase/include -Itests -o build/libfuzz/fuzz tests/fuzz_format.c $(ENGINE) -lm
	build/libfuzz/fuzz -max_total_time=$(FUZZ_SECS) -max_len=60000 build/libfuzz/corpus

wav: $(OUT)/fzb_render
	mkdir -p build/wav
	$(OUT)/fzb_render --wav build/wav

# shift-base is left out: fm1-base's fastmath.h (fm_exp2_nf) shifts a negative int left, which C99 leaves undefined
# and every compiler FizzBang uses does as intended. It is fm1-base's file; the fix is upstream (docs/PHASE1_REPORT.md).
sanitize:
	$(MAKE) OUT=build/sanitize CFLAGS="-O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -fno-omit-frame-pointer" test

clean:
	rm -rf build

.PHONY: kits kit-audit kit-wavs shots site companion-test emu-test wasm-golden all test golden wav sanitize libfuzz sim sim-sanitize clean

# SPDX-License-Identifier: GPL-3.0-only
# FizzBang's host builds: the engine's offline renderer and its tests. The firmware, the host simulator and the
# browser emulator build through fm1-base (./build.sh).
#   make            the renderer and the tests
#   make test       unit tests, then the golden hashes
#   make sanitize   the same under AddressSanitizer and UndefinedBehaviorSanitizer
#   make golden     rewrite tests/golden/engine.txt (after a deliberate change to the sound)
#   make wav        every scene as a WAV file in build/wav
CC ?= cc
OUT := build/host
ENGINE := $(wildcard app/engine/*.c)
CFLAGS_COMMON := -std=c99 -ffp-contract=off -Wall -Wextra -Wpedantic -Wdouble-promotion -Wfloat-conversion \
                 -Iapp/engine -Ibase/include -Ihost
CFLAGS ?= -O2
ENGINE_STRICT := -Werror -Wconversion -Wno-sign-conversion

all: $(OUT)/fzb_render $(OUT)/engine_test

$(OUT)/engine.a: $(ENGINE) app/engine/*.h | $(OUT)
	rm -f $(OUT)/eng_*.o
	for f in $(ENGINE); do $(CC) $(CFLAGS) $(CFLAGS_COMMON) $(ENGINE_STRICT) -c $$f -o $(OUT)/eng_$$(basename $$f .c).o || exit 1; done
	ar rcs $@ $(OUT)/eng_*.o

$(OUT)/fzb_render: host/fzb_render.c host/scenes.c host/scenes.h $(OUT)/engine.a
	$(CC) $(CFLAGS) $(CFLAGS_COMMON) -o $@ host/fzb_render.c host/scenes.c $(OUT)/engine.a -lm

$(OUT)/engine_test: tests/engine_test.c host/scenes.c host/scenes.h $(OUT)/engine.a
	$(CC) $(CFLAGS) $(CFLAGS_COMMON) -o $@ tests/engine_test.c host/scenes.c $(OUT)/engine.a -lm

$(OUT):
	mkdir -p $(OUT)

test: all
	$(OUT)/engine_test
	$(OUT)/fzb_render --check tests/golden/engine.txt

golden: $(OUT)/fzb_render
	$(OUT)/fzb_render --write tests/golden/engine.txt

wav: $(OUT)/fzb_render
	mkdir -p build/wav
	$(OUT)/fzb_render --wav build/wav

# shift-base is left out: fm1-base's fastmath.h (fm_exp2_nf) shifts a negative int left, which C99 leaves undefined
# and every compiler FizzBang uses does as intended. It is fm1-base's file; the fix is upstream (docs/PHASE1_REPORT.md).
sanitize:
	$(MAKE) OUT=build/sanitize CFLAGS="-O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -fno-omit-frame-pointer" test

clean:
	rm -rf build

.PHONY: all test golden wav sanitize clean

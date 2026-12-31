HILEN_TEST_COMPILER ?= hl
ARCHES = arm64 x86_64 wasm32
OBJECTS = $(ARCHES:%=native/codecs-%.o)

.PHONY: video test
video: $(OBJECTS)
	"$(HILEN_TEST_COMPILER)" build -O0 --lib .

target/input/.ready: native/prepare.sh
	mkdir -p target/input
	sh native/prepare.sh
	touch $@

native/codecs-%.o: target/input/.ready native/sections.ld native/build.sh native/color.h native/bindings.c native/video_bindings.h native/io.c native/scan.c native/support.c
	bash native/build.sh $*

test: video
	cd tests && "$(HILEN_TEST_COMPILER)" test .

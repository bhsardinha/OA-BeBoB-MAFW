# OzonicEmu MIDI driver (README.md). Built on the build PC (Xcode 9.4.1, 10.13 SDK): universal i386 + x86_64, runs on 10.6 and later.
SDK    := $(shell xcrun --sdk macosx --show-sdk-path)
CC     := xcrun clang -isysroot $(SDK) -mmacosx-version-min=10.6 -arch i386 -arch x86_64 -std=c99 -Wall -Wextra -O2
BUNDLE := build/OzonicEmu.plugin

all: $(BUNDLE)
$(BUNDLE): ozemu.c Info.plist
	mkdir -p $(BUNDLE)/Contents/MacOS
	$(CC) -bundle -o $(BUNDLE)/Contents/MacOS/OzonicEmu ozemu.c -framework CoreFoundation -framework CoreMIDI
	cp Info.plist $(BUNDLE)/Contents/Info.plist
clean:
	rm -rf build

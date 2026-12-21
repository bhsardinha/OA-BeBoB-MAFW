# OpenAudio Riddle (plan docs/BUILD_OZONIC_PLAN_v3.md §5; openaudio-riddle/docs/RIDDLE_PLAN_v1.md). Built on the build PC for Classic (Xcode 9.4.1 /
# Swift 4.1 / 10.13 SDK) and Modern; the logic and tests also build on the dev Mac.
#   make test        host tests of the protocol, definition, transfers and files against M-Audio's Ozonic definition (private ENIGMA copy)
# ENIGMA = the Enigma 1.2.2 Definitions folder (private, _vendor/): the app bundles the Ozonic definition from there; the public tree has none.
ENIGMA ?= ../../_vendor/Enigma-1.2.2/Enigma.app/Contents/Resources/Definitions
# Enigma's parameter libraries (.ell, private like the definition; inside the built app only) and Riddle's own (public, Library/)
ENIGMALIB ?= $(ENIGMA)/../Library
LIBRARY  := Library
SDK    := $(shell xcrun --sdk macosx --show-sdk-path)
SWIFTC := xcrun swiftc -sdk $(SDK) -target x86_64-apple-macosx10.13
MAFW   ?= ../../openaudio-mafw-bebob
STYLE  := $(MAFW)/control-panel/Sources/Theme.swift $(MAFW)/control-panel/Sources/Widgets.swift \
          $(MAFW)/control-panel/Sources/FaderLaw.swift $(MAFW)/control-panel/Sources/MaKeys.swift
SRCS   := $(wildcard Sources/*.swift)
LOGIC  := Sources/RiddleSysex.swift Sources/RiddleDefinition.swift Sources/RiddleTransfer.swift Tests/RiddleKeyboardSim.swift Sources/RiddleFiles.swift \
          Sources/RiddleLibrary.swift Sources/RiddleSetup.swift Sources/RiddleBanks.swift Sources/RiddleDescribe.swift Sources/RiddleDocument.swift Sources/RiddleStarter.swift Sources/RiddleAutoLayout.swift Sources/RiddleLearn.swift
BUILD  := build
APP    := $(BUILD)/OpenAudio Riddle.app

.PHONY: typecheck test app clean
typecheck:
	$(SWIFTC) -typecheck $(STYLE) $(SRCS)

test: $(BUILD)/riddle-tests
	$(BUILD)/riddle-tests "$(ENIGMA)" "$(LIBRARY)"

$(BUILD)/riddle-tests: $(LOGIC) Tests/RiddleTests.swift
	mkdir -p $(BUILD)/t && cp Tests/RiddleTests.swift $(BUILD)/t/main.swift
	$(SWIFTC) -o $@ $(LOGIC) $(BUILD)/t/main.swift

# the Ozonic definition (private, from ENIGMA) goes into the bundle; built without it the app asks for an Enigma Definitions folder
app:
	mkdir -p "$(APP)/Contents/MacOS" "$(APP)/Contents/Resources/Definitions"
	$(SWIFTC) -O -o "$(APP)/Contents/MacOS/OpenAudio Riddle" $(STYLE) $(SRCS)
	cp Info.plist "$(APP)/Contents/Info.plist"
	cp ../NOTICE.md Resources/Riddle.icns "$(APP)/Contents/Resources/"
	rm -rf "$(APP)/Contents/Resources/Library" && mkdir -p "$(APP)/Contents/Resources/Library"
	if [ -d "$(ENIGMALIB)" ]; then cp -R "$(ENIGMALIB)" "$(APP)/Contents/Resources/Library/Enigma"; fi
	if [ -d "$(LIBRARY)" ]; then cp -R "$(LIBRARY)" "$(APP)/Contents/Resources/Library/Riddle"; fi
	if [ -d "$(ENIGMA)/Ozonic.eld" ]; then rm -rf "$(APP)/Contents/Resources/Definitions/Ozonic.eld"; cp -R "$(ENIGMA)/Ozonic.eld" "$(ENIGMA)/Globals.xml" "$(ENIGMA)/Mac.xml" "$(APP)/Contents/Resources/Definitions/"; fi
	$(MAFW)/scripts/bundle-swift-runtime.sh "$(APP)" "OpenAudio Riddle"

clean:
	rm -rf $(BUILD)

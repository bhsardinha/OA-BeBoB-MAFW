# OpenAudio Glue - DSP chain. Must build on the build PC (10.13.6, Xcode 9.4.1): C++17 language, C++14 library (G2).
#   make            -> build/libgluedsp.a
#   make test       -> build/glue-tests (the chain), build/fx-tests (the FX buses) and build/align-tests (the phase align), runs them
#   make bench      -> build/glue-bench (runs it; see ../tools/README.md)
#   make listen     -> build/glue-listen (plays a file through the chain; see ../tools/README.md)
CXX      ?= clang++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -arch x86_64 -mmacosx-version-min=10.13
SRC      = AirwindowsMono.cpp AirwindowsVerbs.cpp GlueTransformer.cpp GlueEQ.cpp GlueComp.cpp GluePresets.cpp GlueChain.cpp GlueEcho.cpp GlueFX.cpp GlueAlign.cpp \
           GlueOversample.cpp GlueTriode.cpp GlueVariMu.cpp GlueMatched.cpp GlueTapeContour.cpp GlueTransport.cpp GlueProto.cpp GlueMaster.cpp GlueBusComp.cpp GlueMix.cpp GlueStrip.cpp
OBJ      = $(SRC:%.cpp=build/%.o)
HDR      = Glue.h AirwindowsMono.h AirwindowsVerbs.h GlueTransformer.h GlueEQ.h GlueComp.h GlueFX.h GlueEcho.h GlueFilters.h GlueAlign.h \
           GlueOversample.h GlueTriode.h GlueVariMu.h GlueMatched.h GlueTapeContour.h GlueLevelMatch.h GlueTransport.h GlueProto.h GlueMaster.h GlueBusComp.h GlueMix.h GlueStrip.h GlueFast.h GlueStages.h

all: build/libgluedsp.a

build/%.o: %.cpp $(HDR)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/libgluedsp.a: $(OBJ)
	rm -f $@
	ar rcs $@ $(OBJ)

build/glue-tests: tests/glue_tests.cpp build/libgluedsp.a
	$(CXX) $(CXXFLAGS) $< build/libgluedsp.a -o $@

build/glue-bench: ../tools/glue-bench/glue_bench.cpp build/libgluedsp.a
	$(CXX) $(CXXFLAGS) -I. $< build/libgluedsp.a -o $@

build/glue-listen: ../tools/glue-listen/glue_listen.cpp build/libgluedsp.a
	$(CXX) $(CXXFLAGS) -I. $< build/libgluedsp.a -framework AudioToolbox -framework CoreAudio -framework CoreFoundation -o $@

build/fx-tests: tests/fx_tests.cpp build/libgluedsp.a
	$(CXX) $(CXXFLAGS) $< build/libgluedsp.a -o $@

build/align-tests: tests/align_tests.cpp build/libgluedsp.a
	$(CXX) $(CXXFLAGS) $< build/libgluedsp.a -o $@

listen: build/glue-listen

build/mix-tests: tests/mix_tests.cpp build/libgluedsp.a
	$(CXX) $(CXXFLAGS) $< build/libgluedsp.a -o $@

build/strip-tests: tests/strip_tests.cpp build/libgluedsp.a
	$(CXX) $(CXXFLAGS) $< build/libgluedsp.a -o $@

build/strip-dump: tests/strip_dump.cpp build/libgluedsp.a
	$(CXX) $(CXXFLAGS) $< build/libgluedsp.a -o $@

build/strip-cost: tests/strip_cost.cpp build/libgluedsp.a
	$(CXX) $(CXXFLAGS) $< build/libgluedsp.a -o $@
cost: build/strip-cost
	./build/strip-cost

test: build/glue-tests build/fx-tests build/align-tests build/mix-tests build/strip-tests
	./build/glue-tests
	./build/fx-tests
	./build/align-tests
	./build/mix-tests
	./build/strip-tests

bench: build/glue-bench
	./build/glue-bench

clean:
	rm -rf build

.PHONY: all test bench listen clean

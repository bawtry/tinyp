# Direct build for TinyP.  CMake remains supported; this Makefile deliberately
# keeps its generated files out of CMake's build/ directory.

CXX ?= c++
AR ?= ar
ARFLAGS ?= rcs
PYTHON ?= python3

INCLUDE_DIR := include
BUILD_DIR := .make
OBJECT_DIR := $(BUILD_DIR)/obj
OUT_DIR := out
LIB_DIR := $(OUT_DIR)/lib
BIN_DIR := $(OUT_DIR)/bin

LIBRARY := $(LIB_DIR)/libtinyp.a
TOOL := $(BIN_DIR)/tinyp_tool

# tinyp/sources.list is shared with tinyp/CMakeLists.txt so the two build
# systems cannot disagree about what the library contains.  It holds one name
# per line, relative to tinyp/, which is what CMake wants; prefix it here.
# $(file <) needs GNU Make 4.2+; $(shell cat ...) is the portable equivalent.
LIB_SOURCES_LIST := tinyp/sources.list
LIB_SOURCES := $(addprefix tinyp/,$(strip $(file < $(LIB_SOURCES_LIST))))
TOOL_SOURCES := tinyp_tool/main.cpp

LIB_OBJECTS := $(LIB_SOURCES:%.cpp=$(OBJECT_DIR)/%.o)
TOOL_OBJECTS := $(TOOL_SOURCES:%.cpp=$(OBJECT_DIR)/%.o)
OBJECTS := $(LIB_OBJECTS) $(TOOL_OBJECTS)
DEPENDENCIES := $(OBJECTS:.o=.d)

# Likewise shared with tinyp_tool/CMakeLists.txt.  These names are already
# relative to tinyp_tool/, which is where the copy rule below looks for them.
RUNTIME_FILES_LIST := tinyp_tool/runtime.list
RUNTIME_FILES := $(strip $(file < $(RUNTIME_FILES_LIST)))
RUNTIME_OUTPUTS := $(RUNTIME_FILES:%=$(BIN_DIR)/%)

# Match CMake's strict C++23 configuration while preserving caller-provided
# optimization, linker, and library flags.  The optimization level is a plain
# '?=' default rather than an override: 'make CXXFLAGS=-O0 -g' replaces it
# outright, which is the point.  Without it an unqualified 'make' produces an
# unoptimized build, matching neither CMake's Release nor anyone's expectation of
# a default build.
CXXFLAGS ?= -O2

# Warnings live in their own variable rather than in the CXXFLAGS default, so
# that overriding the optimization level does not silently drop them.  They are
# appended after $(CXXFLAGS) and so win any conflict with it; to suppress one,
# extend this variable instead: make WARNFLAGS='-Wall -Wextra -Wno-unused-parameter'.
WARNFLAGS ?= -Wall -Wextra

override CPPFLAGS += -I$(INCLUDE_DIR)
override CXXFLAGS += -std=c++23 -MMD -MP $(WARNFLAGS)

.PHONY: all tinyp tinyp_tool test clean help

all: tinyp tinyp_tool

tinyp: $(LIBRARY)

tinyp_tool: $(TOOL)

$(LIBRARY): $(LIB_OBJECTS) | $(LIB_DIR)
	$(AR) $(ARFLAGS) $@ $^

$(TOOL): $(TOOL_OBJECTS) $(LIBRARY) $(RUNTIME_OUTPUTS) | $(BIN_DIR)
	$(CXX) $(LDFLAGS) -o $@ $(TOOL_OBJECTS) $(LIBRARY) $(LDLIBS)

$(OBJECT_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c -o $@ $<

$(BIN_DIR)/%.txt: tinyp_tool/%.txt | $(BIN_DIR)
	cp $< $@

$(LIB_DIR) $(BIN_DIR):
	mkdir -p $@

# The CMake configuration registers these same README and regression transcript
# checks with CTest when Python is available.
test: all
	$(PYTHON) scripts/check_transcripts.py --bindir $(BIN_DIR)

clean:
	$(RM) -r $(BUILD_DIR) $(OUT_DIR)

# One target per pair of arguments; printf reuses the format until they run out,
# so the column stays aligned when a target is added without anyone counting
# spaces.  Widen the field if a target name ever outgrows it.
help:
	@printf '%-15s %s\n' \
	  'make [all]' 'Build libtinyp.a and tinyp_tool.' \
	  'make tinyp' 'Build out/lib/libtinyp.a.' \
	  'make tinyp_tool' 'Build out/bin/tinyp_tool and sample input files.' \
	  'make test' 'Run README and regression transcript checks.' \
	  'make clean' 'Remove Makefile build outputs.'

-include $(DEPENDENCIES)

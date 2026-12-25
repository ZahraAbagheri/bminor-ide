
# Plain Makefile alternative to CMake (GNU make + g++ or clang++).
#   make            build bminor
#   make test       build and run unit tests and golden tests
#   make clean      remove build artifacts

CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic -Wshadow
CPPFLAGS += -Isrc

CORE_SRC := src/common/source.cpp \
            src/common/diagnostics.cpp \
            src/lexer/token.cpp \
            src/lexer/lexer.cpp \
            src/ast/ast.cpp \
            src/ast/ast_printer.cpp \
            src/parser/parser.cpp \
            src/semantic/resolver.cpp \
            src/semantic/type_checker.cpp \
            src/intellisense/completion.cpp \
            src/intellisense/hover.cpp \
            src/highlight/highlighter.cpp \
            src/highlight/ansi_renderer.cpp \
            src/highlight/html_renderer.cpp

TEST_SRC := tests/test_main.cpp \
            tests/test_lexer.cpp \
            tests/test_parser.cpp \
            tests/test_highlighter.cpp \
            tests/test_robustness.cpp \
            tests/test_symbol_table.cpp \
            tests/test_resolver.cpp \
            tests/test_type_checker.cpp \
            tests/test_completion.cpp \
            tests/test_hover.cpp \
            tests/test_diagnostics.cpp

OBJDIR   := out
CORE_OBJ := $(CORE_SRC:%.cpp=$(OBJDIR)/%.o)
TEST_OBJ := $(TEST_SRC:%.cpp=$(OBJDIR)/%.o)
GOLDEN   := $(basename $(notdir $(wildcard tests/golden/*.bminor)))

ifeq ($(OS),Windows_NT)
    EXEEXT := .exe
else
    EXEEXT :=
endif

BMINOR := bminor$(EXEEXT)
TEST_BIN := bminor_tests$(EXEEXT)

.PHONY: all test clean

all: $(BMINOR)

$(BMINOR): $(CORE_OBJ) $(OBJDIR)/src/main.o
	$(CXX) $(CXXFLAGS) -o $@ $^

$(TEST_BIN): $(CORE_OBJ) $(TEST_OBJ)
	$(CXX) $(CXXFLAGS) -o $@ $^

$(OBJDIR)/%.o: %.cpp
	@mkdir -p "$(dir $@)"
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

test: $(BMINOR) $(TEST_BIN)
	./$(TEST_BIN)
	@if command -v cmake >/dev/null 2>&1; then \
	  for c in $(GOLDEN); do \
	    echo "Running golden test: $$c"; \
	    cmake "-DBMINOR=$(CURDIR)/$(BMINOR)" "-DDIR=$(CURDIR)/tests/golden" "-DCASE=$$c" -P tests/golden.cmake || exit 1; \
	  done; \
	else echo "cmake not found: golden tests skipped"; fi

clean:
	rm -rf "$(OBJDIR)" bminor bminor.exe bminor_tests bminor_tests.exe

-include $(CORE_OBJ:.o=.d) $(TEST_OBJ:.o=.d) $(OBJDIR)/src/main.d

# Plain Makefile alternative to CMake (GNU make + g++ or clang++).
#   make            build ./bminor
#   make test       build and run the unit tests (and the golden tests if cmake is installed)
#   make clean

CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic -Wshadow
CPPFLAGS += -Isrc

CORE_SRC := src/common/source.cpp src/common/diagnostics.cpp \
            src/lexer/token.cpp src/lexer/lexer.cpp \
            src/ast/ast.cpp src/ast/ast_printer.cpp \
                        src/parser/parser.cpp \
            src/semantic/resolver.cpp \
            src/semantic/type_checker.cpp \
            src/intellisense/completion.cpp \
            src/highlight/highlighter.cpp src/highlight/ansi_renderer.cpp src/highlight/html_renderer.cpp
TEST_SRC := tests/test_main.cpp tests/test_lexer.cpp tests/test_parser.cpp \
            tests/test_highlighter.cpp tests/test_robustness.cpp tests/test_symbol_table.cpp tests/test_resolver.cpp tests/test_type_checker.cpp tests/test_completion.cpp tests/test_diagnostics.cpp

OBJDIR   := out
CORE_OBJ := $(CORE_SRC:%.cpp=$(OBJDIR)/%.o)
TEST_OBJ := $(TEST_SRC:%.cpp=$(OBJDIR)/%.o)
GOLDEN   := $(basename $(notdir $(wildcard tests/golden/*.bminor)))

.PHONY: all test clean

all: bminor

bminor: $(CORE_OBJ) $(OBJDIR)/src/main.o
	$(CXX) $(CXXFLAGS) -o $@ $^

bminor_tests: $(CORE_OBJ) $(TEST_OBJ)
	$(CXX) $(CXXFLAGS) -o $@ $^

$(OBJDIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

test: bminor bminor_tests
	./bminor_tests
	@if command -v cmake >/dev/null 2>&1; then \
	  for c in $(GOLDEN); do \
	    cmake -DBMINOR=$(CURDIR)/bminor -DDIR=$(CURDIR)/tests/golden -DCASE=$$c -P tests/golden.cmake || exit 1; \
	  done; \
	else echo "cmake not found: golden tests skipped"; fi

clean:
	rm -rf $(OBJDIR) bminor bminor_tests

-include $(CORE_OBJ:.o=.d) $(TEST_OBJ:.o=.d) $(OBJDIR)/src/main.d

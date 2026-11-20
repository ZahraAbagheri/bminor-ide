// main.cpp - command-line driver for the B-Minor front-end.
#include <cstring>
#include <iostream>
#include <string>

#include "common/diagnostics.hpp"
#include "common/source.hpp"
#include "lexer/lexer.hpp"

using namespace bminor;

int main(int argc, char** argv) {
    std::string path;
    bool tokens = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--tokens") == 0) tokens = true;
        else path = argv[i];
    }
    if (path.empty()) {
        std::cerr << "usage: bminor [--tokens] <file.bminor>\n";
        return 2;
    }
    std::unique_ptr<SourceFile> src;
    try {
        src = SourceFile::load(path);
    } catch (const std::exception& e) {
        std::cerr << "bminor: error: " << e.what() << '\n';
        return 2;
    }
    DiagnosticEngine diags;
    Lexer lexer(*src, diags);
    auto toks = lexer.tokenize();
    if (tokens) dumpTokens(std::cout, toks);
    diags.print(std::cerr, false);
    return diags.hasErrors() ? 1 : 0;
}

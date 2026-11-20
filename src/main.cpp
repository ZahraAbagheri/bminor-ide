// main.cpp - command-line driver for the B-Minor front-end.
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>

#include "ast/ast_printer.hpp"
#include "common/diagnostics.hpp"
#include "common/source.hpp"
#include "lexer/lexer.hpp"
#include "parser/parser.hpp"

using namespace bminor;

int main(int argc, char** argv) {
    std::string path, dotPath;
    bool tokens = false, ast = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--tokens") == 0) tokens = true;
        else if (std::strcmp(argv[i], "--ast") == 0) ast = true;
        else if (std::strcmp(argv[i], "--ast-dot") == 0 && i + 1 < argc) dotPath = argv[++i];
        else path = argv[i];
    }
    if (path.empty()) {
        std::cerr << "usage: bminor [--tokens] [--ast] [--ast-dot FILE] <file.bminor>\n";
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
    auto program = parse(toks, diags);
    if (ast) ast::printTree(std::cout, *program);
    if (!dotPath.empty()) {
        std::ofstream out(dotPath);
        ast::printDot(out, *program);
    }
    diags.print(std::cerr, false);
    return diags.hasErrors() ? 1 : 0;
}

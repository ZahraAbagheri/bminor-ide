// main.cpp - command-line driver for the B-Minor front-end (phase 1).
//
// Pipeline:  source -> Lexer -> tokens -> Parser -> AST -> Highlighter -> ANSI / HTML
// Every stage runs even when an earlier one found errors, so the user always
// gets a highlighted view plus the complete list of problems.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>

#ifdef _WIN32
#include <io.h>
#define BMINOR_ISATTY _isatty
#define BMINOR_FILENO _fileno
#else
#include <unistd.h>
#define BMINOR_ISATTY isatty
#define BMINOR_FILENO fileno
#endif

#include "ast/ast_printer.hpp"
#include "common/diagnostics.hpp"
#include "common/source.hpp"
#include "highlight/ansi_renderer.hpp"
#include "highlight/highlighter.hpp"
#include "highlight/html_renderer.hpp"
#include "lexer/lexer.hpp"
#include "parser/parser.hpp"
#include "semantic/type_checker.hpp"
#include "intellisense/completion.hpp"
#include <limits>

using namespace bminor;

namespace {

constexpr const char* kVersion = "bminor-ide 2.0.0 (phase 2)";

constexpr const char* kUsage = R"(Usage: bminor [options] <file.bminor | ->

B-Minor front-end: lexer, recursive-descent parser, AST and AST-based
syntax highlighter. Reads standard input when the file is "-".

Output modes (can be combined; --highlight is the default when none is given):
  --tokens             print the token stream (location, category, kind, lexeme)
  --ast                print the abstract syntax tree
  --ast-dot FILE       write the AST in Graphviz DOT format
  --highlight          print the source with ANSI colors
  --html FILE          write a standalone highlighted HTML page

  --check              run semantic analysis
  --diagnostics-json   run analysis and print JSON diagnostics
  --complete OFFSET    suggest completions at byte offset (zero-based)
  --hover OFFSET       show symbol information at byte offset (zero-based)

Options:
  -n, --line-numbers   line numbers in --highlight output (HTML always has them)
  --colors=256|16      ANSI palette for --highlight (default: 256)
  --no-color           plain diagnostics (default: colored when stderr is a terminal)
  -q, --quiet          do not print diagnostics
  -h, --help           show this help
  --version            show the version

Exit status: 0 no errors, 1 lexical/syntax errors found, 2 usage or I/O error.
)";

struct Options {
    std::string input;
    bool check = false;
    bool json = false;
    bool completion = false;
    bool hover = false;
    uint32_t offset = 0;
    bool tokens = false;
    bool ast = false;
    bool highlight = false;
    std::string dotPath;
    std::string htmlPath;
    bool lineNumbers = false;
    AnsiPalette palette = AnsiPalette::Xterm256;
    int diagColor = -1;  // -1 auto, 0 off, 1 on
    bool quiet = false;
};

// Returns 0 to continue, or the exit code to stop with.
int parseArgs(int argc, char** argv, Options& o) {
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto needValue = [&](const char* opt) -> std::string {
            if (i + 1 >= argc) {
                std::cerr << "bminor: error: option " << opt << " needs a file name\n";
                return {};
            }
            return argv[++i];
        };
        if (a == "-h" || a == "--help") {
            std::cout << kUsage;
            return -1;
        } else if (a == "--version") {
            std::cout << kVersion << '\n';
            return -1;
        } else if (a == "--check") {
            o.check = true;
        } else if (a == "--diagnostics-json") {
            o.check = o.json = true;
        } else if (a == "--complete" || a == "--hover") {
            const bool isHover = a == "--hover";
            auto v = needValue(isHover ? "--hover" : "--complete");
            try { size_t n=0; auto x=std::stoull(v,&n); if(n!=v.size() || x>std::numeric_limits<uint32_t>::max()) return 2; o.offset=static_cast<uint32_t>(x); } catch(...) { return 2; }
            o.completion = !isHover;
            o.hover = isHover;
            o.check = true;
        } else if (a == "--tokens") {
            o.tokens = true;
        } else if (a == "--ast") {
            o.ast = true;
        } else if (a == "--highlight") {
            o.highlight = true;
        } else if (a == "--ast-dot") {
            o.dotPath = needValue("--ast-dot");
            if (o.dotPath.empty()) return 2;
        } else if (a == "--html") {
            o.htmlPath = needValue("--html");
            if (o.htmlPath.empty()) return 2;
        } else if (a == "-n" || a == "--line-numbers") {
            o.lineNumbers = true;
        } else if (a == "--colors=256") {
            o.palette = AnsiPalette::Xterm256;
        } else if (a == "--colors=16") {
            o.palette = AnsiPalette::Basic16;
        } else if (a == "--no-color") {
            o.diagColor = 0;
        } else if (a == "-q" || a == "--quiet") {
            o.quiet = true;
        } else if (a.size() > 1 && a[0] == '-' && a != "-") {
            std::cerr << "bminor: error: unknown option '" << a << "' (see --help)\n";
            return 2;
        } else if (!o.input.empty()) {
            std::cerr << "bminor: error: only one input file is supported\n";
            return 2;
        } else {
            o.input = a;
        }
    }
    if (o.input.empty()) {
        std::cerr << kUsage;
        return 2;
    }
    if (!o.check && !o.tokens && !o.ast && !o.highlight && o.dotPath.empty() && o.htmlPath.empty()) o.highlight = true;
    return 0;
}

bool writeFile(const std::string& path, const std::string& content) {
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        std::cerr << "bminor: error: cannot write '" << path << "'\n";
        return false;
    }
    out << content;
    return static_cast<bool>(out);
}

}  // namespace

int main(int argc, char** argv) {
    Options opt;
    if (int rc = parseArgs(argc, argv, opt); rc != 0) return rc < 0 ? 0 : rc;

    std::unique_ptr<SourceFile> source;
    try {
        source = SourceFile::load(opt.input);
    } catch (const std::exception& e) {
        std::cerr << "bminor: error: " << e.what() << '\n';
        return 2;
    }

    // 1. Lexical analysis (comments are kept in the stream for the highlighter).
    DiagnosticEngine diags;
    Lexer lexer(*source, diags);
    std::vector<Token> tokens = lexer.tokenize();

    // 2. Syntax analysis -> AST (the parser ignores comments and INVALID tokens).
    std::unique_ptr<ast::Program> program = parse(tokens, diags);
    Resolver resolver(diags);
    if (opt.check) {
        program->accept(resolver);
        TypeChecker checker(diags);
        program->accept(checker);
    }
    if (opt.completion || opt.hover) {
        if (opt.offset > source->text().size()) { std::cerr << "invalid source offset\n"; return 2; }
    }
    if (opt.hover) {
        bool found = false;
        for (const auto& entry : resolver.bindings) {
            const auto* id = dynamic_cast<const ast::Identifier*>(entry.first);
            const Symbol* symbol = entry.second;
            if (!id || !symbol) continue;
            const uint32_t begin = id->loc.offset;
            const uint32_t end = begin + static_cast<uint32_t>(id->name.size());
            if (opt.offset < begin || opt.offset > end) continue;
            const char* kind = symbol->kind == SymbolKind::Function ? "function" :
                               symbol->kind == SymbolKind::Parameter ? "parameter" : "variable";
            std::cout << "name: " << symbol->name << '\n'
                      << "kind: " << kind << '\n'
                      << "type: " << (symbol->type ? symbol->type->str() : "<unknown>") << '\n'
                      << "declared at: " << symbol->definition_loc.shortStr() << '\n';
            if (symbol->kind == SymbolKind::Function)
                std::cout << "signature: " << (symbol->signature ? symbol->signature->str() : "<unknown>") << '\n';
            std::cout << "references: " << symbol->references.size() << '\n';
            found = true;
            break;
        }
        if (!found) std::cout << "no symbol at the requested offset\n";
    }
    if (opt.completion) {
        const Scope* scope = &resolver.table.global();
        uint32_t best = 0;
        for (const auto& entry : resolver.scopes) {
            auto block = dynamic_cast<const ast::Block*>(entry.first);
            if (block && block->loc.offset <= opt.offset && (!block->endLoc.valid() || opt.offset <= block->endLoc.offset) && block->loc.offset >= best) {
                best = block->loc.offset; scope = entry.second;
            }
        }
        auto context = completionContext(std::string_view(source->text()).substr(0,opt.offset), *scope);
        for (const auto& item : complete(*scope,context,opt.offset))
            std::cout << item.name << '\t' << item.kind << '\t' << item.type << '\n';
    }
    diags.sortByLocation();

    // 3. Outputs.
    if (opt.tokens) dumpTokens(std::cout, tokens);
    if (opt.ast) {
        if (opt.tokens) std::cout << '\n';
        ast::printTree(std::cout, *program);
    }
    bool ioOk = true;
    if (!opt.dotPath.empty()) {
        std::ofstream dot(opt.dotPath);
        if (!dot) {
            std::cerr << "bminor: error: cannot write '" << opt.dotPath << "'\n";
            ioOk = false;
        } else {
            ast::printDot(dot, *program);
        }
    }
    if (opt.highlight || !opt.htmlPath.empty()) {
        std::vector<Highlight> highlights = computeHighlights(tokens, program.get(), diags);
        if (opt.highlight) {
            AnsiOptions ao;
            ao.palette = opt.palette;
            ao.lineNumbers = opt.lineNumbers;
            std::cout << renderAnsi(*source, highlights, ao);
        }
        if (!opt.htmlPath.empty()) ioOk &= writeFile(opt.htmlPath, renderHtml(*source, highlights, diags));
    }
    std::cout.flush();

    if (opt.json) diags.printJson(std::cout);
    if (!opt.quiet && !opt.json) {
        bool color = opt.diagColor == 1 || (opt.diagColor == -1 && BMINOR_ISATTY(BMINOR_FILENO(stderr)));
        diags.print(std::cerr, color);
    }
    if (!ioOk) return 2;
    return diags.hasErrors() ? 1 : 0;
}

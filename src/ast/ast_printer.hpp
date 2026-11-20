// ast_printer.hpp - human readable dumps of the AST.
//
// The AST is first converted into a small generic tree (TreeView: a label
// plus labelled children). Both output formats are produced from that tree,
// so adding a node type only requires describing it once.
//
// Text format (matches the example in the project spec):
//   ReturnStmt(loc=3:5)
//     value: BinaryExpr(op='*', loc=3:12)
//       left: Identifier(name='n', loc=3:12)
//       right: CallExpr(callee='factorial', loc=3:16)
//         args[0]: BinaryExpr(op='-', loc=3:26)
#pragma once

#include <iosfwd>
#include <string>
#include <utility>
#include <vector>

#include "ast/ast.hpp"

namespace bminor::ast {

struct TreeView {
    std::string label;
    std::vector<std::pair<std::string, TreeView>> children;  // (edge label, subtree)
};

/// Builds the generic view of a subtree.
TreeView describe(Node& root);

/// Indented text dump.
void printTree(std::ostream& os, Node& root);

/// Graphviz DOT dump; render with:  dot -Tsvg ast.dot -o ast.svg
void printDot(std::ostream& os, Node& root);

}  // namespace bminor::ast

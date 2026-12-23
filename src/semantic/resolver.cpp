
#include "semantic/resolver.hpp"

namespace bminor {
using namespace ast;

namespace {
using InitializationState = std::vector<std::pair<Symbol*, bool>>;

InitializationState captureInitialization(Scope* scope) {
    InitializationState state;
    for (auto* active = scope; active; active = active->parent) {
        for (auto& entry : active->symbols) {
            Symbol* symbol = entry.second.get();
            if (symbol->kind == SymbolKind::Variable ||
                symbol->kind == SymbolKind::Parameter)
                state.emplace_back(symbol, symbol->is_initialized);
        }
    }
    return state;
}

void restoreInitialization(const InitializationState& state) {
    for (const auto& entry : state)
        entry.first->is_initialized = entry.second;
}
}


TypePtr Resolver::convert(TypeSpec* t) {
    if (!t)
        return SemanticType::primitive(SemanticKind::Error);

    switch (t->typeKind) {
        case TypeKind::Integer:
            return SemanticType::primitive(SemanticKind::Integer);

        case TypeKind::Boolean:
            return SemanticType::primitive(SemanticKind::Boolean);

        case TypeKind::Char:
            return SemanticType::primitive(SemanticKind::Char);

        case TypeKind::String:
            return SemanticType::primitive(SemanticKind::String);

        case TypeKind::Void:
            return SemanticType::primitive(SemanticKind::Void);

        case TypeKind::Array: {
            std::optional<std::int64_t> n;

            if (auto p = dynamic_cast<IntLiteral*>(t->arraySize.get()))
                n = p->value;

            return SemanticType::array(
                convert(t->element.get()), n);
        }
    }

    return SemanticType::primitive(SemanticKind::Error);
}

TypePtr Resolver::signature(FuncDecl& f) {
    std::vector<TypePtr> p;

    for (auto& x : f.params)
        p.push_back(convert(x->declType.get()));

    return SemanticType::function(
        convert(f.returnType.get()), p);
}

void Resolver::declare(
    Decl& d, TypePtr t, SymbolKind k, bool defined) {

    d.type = t;

    if (auto old = current->local(d.name)) {
        if (k == SymbolKind::Function &&
            old->kind == k &&
            sameType(t, old->type) &&
            !(defined && old->defined)) {

            old->defined |= defined;
            bindings[&d] = old;
            return;
        }

        diag.error(
            Phase::Semantic,
            d.loc,
            d.name.size(),
            "duplicate or conflicting declaration: " + d.name);

        return;
    }

    if (current->parent &&
        current->parent->lookup(d.name)) {

        diag.warning(
            Phase::Semantic,
            d.loc,
            d.name.size(),
            "declaration shadows: " + d.name);
    }

    Symbol s;
    s.name = d.name;
    s.type = t;
    s.kind = k;
    s.definition_loc = d.loc;
    s.defined = defined;
    // Global variables are not considered initialized until their declaration
    // is visited in source order during the resolution pass.
    s.is_initialized = k == SymbolKind::Function;

    if (k == SymbolKind::Function)
        s.signature = t;

    bindings[&d] = current->insert(std::move(s));
}

// Report unused local variables in all nested scopes.
static void reportUnused(
    const Scope& scope, DiagnosticEngine& diag) {

    for (const auto& entry : scope.symbols) {
        const auto& s = *entry.second;

        if (scope.parent &&
            s.kind == SymbolKind::Variable &&
            !s.is_used) {

            diag.info(
                Phase::Semantic,
                s.definition_loc,
                s.name.size(),
                "unused variable: " + s.name);
        }
    }

    for (const auto& child : scope.children)
        reportUnused(*child, diag);
}

void Resolver::visit(Program& p) {
    current = &table.global();
    scopes[&p] = current;

    // First pass: collect global declarations.
    globalPass = true;

    for (auto& d : p.decls)
        if (d)
            d->accept(*this);

    // Second pass: resolve declarations and references.
    globalPass = false;

    for (auto& d : p.decls)
        if (d)
            d->accept(*this);

    reportUnused(table.global(), diag);
}

void Resolver::visit(VarDecl& d) {
    if (globalPass) {
        declare(
            d,
            convert(d.declType.get()),
            SymbolKind::Variable,
            true);

        return;
    }

    if (!d.isGlobal) {
        declare(
            d,
            convert(d.declType.get()),
            SymbolKind::Variable,
            true);
    }

    RecursiveVisitor::visit(d);

    auto it = bindings.find(&d);

    if (it != bindings.end())
        it->second->is_initialized = bool(d.init);
}

void Resolver::visit(FuncDecl& f) {
    if (globalPass) {
        declare(
            f,
            signature(f),
            SymbolKind::Function,
            !f.isPrototype());

        return;
    }

    if (!f.isGlobal) {
        declare(
            f,
            signature(f),
            SymbolKind::Function,
            !f.isPrototype());
    }

    if (!f.body)
        return;

    auto saved = current;
    current = current->child();

    scopes[&f] = current;

    for (auto& p : f.params)
        p->accept(*this);

    scopes[f.body.get()] = current;

    for (auto& s : f.body->stmts)
        if (s)
            s->accept(*this);

    current = saved;
}

void Resolver::visit(Param& p) {
    p.type = convert(p.declType.get());

    if (current->local(p.name)) {
        diag.error(
            Phase::Semantic,
            p.loc,
            p.name.size(),
            "duplicate parameter: " + p.name);

        return;
    }

    if (current->parent &&
        current->parent->lookup(p.name)) {

        diag.warning(
            Phase::Semantic,
            p.loc,
            p.name.size(),
            "parameter shadows: " + p.name);
    }

    Symbol s;
    s.name = p.name;
    s.kind = SymbolKind::Parameter;
    s.type = p.type;
    s.definition_loc = p.loc;
    s.is_initialized = true;

    bindings[&p] = current->insert(std::move(s));
}

void Resolver::visit(Block& b) {
    auto saved = current;

    current = current->child();
    scopes[&b] = current;

    RecursiveVisitor::visit(b);

    current = saved;
}

void Resolver::visit(IfStmt& statement) {
    // The condition is always evaluated, so retain any assignments it makes.
    if (statement.cond)
        statement.cond->accept(*this);

    const auto beforeBranches = captureInitialization(current);
    if (statement.thenStmt)
        statement.thenStmt->accept(*this);
    const auto afterThen = captureInitialization(current);

    restoreInitialization(beforeBranches);
    if (statement.elseStmt)
        statement.elseStmt->accept(*this);
    const auto afterElse = captureInitialization(current);

    // A variable is definitely initialized after an if only when every
    // possible branch initializes it. Without else, the branch may not run.
    for (const auto& entry : beforeBranches) {
        bool initialized = entry.second;
        for (const auto& thenEntry : afterThen)
            if (thenEntry.first == entry.first) initialized = thenEntry.second;
        if (statement.elseStmt) {
            bool elseInitialized = entry.second;
            for (const auto& elseEntry : afterElse)
                if (elseEntry.first == entry.first) elseInitialized = elseEntry.second;
            initialized = initialized && elseInitialized;
        } else {
            initialized = initialized && entry.second;
        }
        entry.first->is_initialized = initialized;
    }
}

void Resolver::visit(ForStmt& statement) {
    // The initializer executes once; the loop body and step may execute zero
    // times, so their assignments cannot establish definite initialization
    // after the loop.
    if (statement.init) statement.init->accept(*this);
    if (statement.cond) statement.cond->accept(*this);
    const auto afterInit = captureInitialization(current);
    if (statement.body) statement.body->accept(*this);
    if (statement.step) statement.step->accept(*this);
    restoreInitialization(afterInit);
}

void Resolver::visit(Identifier& i) {
    auto s = current->lookup(i.name);

    if (!s) {
        diag.error(
            Phase::Semantic,
            i.loc,
            i.name.size(),
            "undefined identifier: " + i.name);

        i.type =
            SemanticType::primitive(SemanticKind::Error);

        return;
    }

    // Global declarations are collected in a preliminary pass so that the
    // resolver can build the complete symbol table. That must not accidentally
    // make a later declaration visible earlier in the source file. Functions
    // become visible at their first declaration (normally a prototype); global
    // variables become visible at their declaration.
    if (s->scope == &table.global() &&
        s->kind != SymbolKind::Parameter &&
        i.loc.offset < s->definition_loc.offset) {
        diag.error(
            Phase::Semantic,
            i.loc,
            i.name.size(),
            (s->kind == SymbolKind::Function
                ? "function used before declaration: "
                : "global variable used before declaration: ") + i.name);
        i.type = SemanticType::primitive(SemanticKind::Error);
        return;
    }

    bindings[&i] = s;
    i.type = s->type;

    s->references.push_back(i.loc);
    s->is_used = true;

    // Warn when a local variable is read before initialization.
    if (s->kind == SymbolKind::Variable &&
        s->scope->parent &&
        !s->is_initialized) {

        diag.warning(
            Phase::Semantic,
            i.loc,
            i.name.size(),
            "variable may be uninitialized: " + i.name);
    }
}

void Resolver::visit(AssignExpr& n) {
    // Resolve the right-hand side before marking
    // the assignment target as initialized.
    if (n.value)
        n.value->accept(*this);

    if (auto i =
        dynamic_cast<Identifier*>(n.target.get())) {

        auto s = current->lookup(i->name);

        if (!s) {
            i->accept(*this);
            return;
        }

        bindings[i] = s;
        i->type = s->type;

        s->references.push_back(i->loc);

        if (s->kind == SymbolKind::Variable ||
            s->kind == SymbolKind::Parameter) {

            s->is_initialized = true;
        }

    } else if (n.target) {
        n.target->accept(*this);
    }
}

} // namespace bminor

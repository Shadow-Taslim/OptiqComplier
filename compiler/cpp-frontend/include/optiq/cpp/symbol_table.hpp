#pragma once

#include <cstddef>
#include <deque>
#include <iosfwd>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "optiq/cpp/token.hpp"
#include "optiq/cpp/type.hpp"

namespace optiq::cpp {

enum class SymbolCategory { Variable, Function, Parameter };
enum class ScopeKind { Global, Function, Block };

struct Symbol {
    std::string name;
    SymbolCategory category = SymbolCategory::Variable;
    Type type = Type::errorType();
    std::size_t scopeId = 0;
    SourceLocation declarationLocation;
    bool isParameter = false;
    bool isDefined = false;
    Type returnType = Type::errorType();
    std::vector<Type> parameterTypes;
};

struct Scope {
    Scope(std::size_t id, ScopeKind kind, std::string name, Scope* parent)
        : id(id), kind(kind), name(std::move(name)), parent(parent) {}

    std::size_t id;
    ScopeKind kind;
    std::string name;
    Scope* parent;
    std::unordered_map<std::string, Symbol*> symbols;

    std::string displayName() const;
};

struct DeclarationResult {
    Symbol* symbol = nullptr;
    Symbol* existing = nullptr;
    bool inserted = false;
};

class SymbolTable {
public:
    SymbolTable();

    Scope& enterFunctionScope(const std::string& functionName);
    Scope& enterBlockScope();
    void leaveScope();
    void reset();

    DeclarationResult declare(Symbol symbol);
    Symbol* lookupCurrent(const std::string& name);
    const Symbol* lookupCurrent(const std::string& name) const;
    Symbol* lookup(const std::string& name);
    const Symbol* lookup(const std::string& name) const;

    Scope& currentScope();
    const Scope& currentScope() const;
    const std::deque<Symbol>& symbols() const { return symbols_; }
    const std::vector<std::unique_ptr<Scope>>& scopes() const { return scopes_; }

private:
    Scope& enterScope(ScopeKind kind, const std::string& name);

    std::vector<std::unique_ptr<Scope>> scopes_;
    std::deque<Symbol> symbols_;
    Scope* current_ = nullptr;
    std::size_t nextScopeId_ = 0;
};

const char* symbolCategoryName(SymbolCategory category);
void printSymbolTable(const SymbolTable& table, std::ostream& output);

} // namespace optiq::cpp

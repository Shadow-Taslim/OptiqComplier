#include "optiq/cpp/symbol_table.hpp"

#include <iomanip>
#include <ostream>
#include <stdexcept>

namespace optiq::cpp {

std::string Scope::displayName() const {
    switch (kind) {
    case ScopeKind::Global: return "Global";
    case ScopeKind::Function: return "Function:" + name;
    case ScopeKind::Block: return "Block:" + std::to_string(id);
    }
    return "Unknown";
}

SymbolTable::SymbolTable() { reset(); }

void SymbolTable::reset() {
    scopes_.clear();
    symbols_.clear();
    current_ = nullptr;
    nextScopeId_ = 0;
    enterScope(ScopeKind::Global, {});
}

Scope& SymbolTable::enterScope(ScopeKind kind, const std::string& name) {
    auto scope = std::make_unique<Scope>(nextScopeId_++, kind, name, current_);
    current_ = scope.get();
    scopes_.push_back(std::move(scope));
    return *current_;
}

Scope& SymbolTable::enterFunctionScope(const std::string& functionName) {
    return enterScope(ScopeKind::Function, functionName);
}

Scope& SymbolTable::enterBlockScope() { return enterScope(ScopeKind::Block, {}); }

void SymbolTable::leaveScope() {
    if (!current_ || !current_->parent) {
        throw std::logic_error("cannot leave the global scope");
    }
    current_ = current_->parent;
}

DeclarationResult SymbolTable::declare(Symbol symbol) {
    if (!current_) throw std::logic_error("symbol table has no active scope");
    if (const auto found = current_->symbols.find(symbol.name); found != current_->symbols.end()) {
        return DeclarationResult{nullptr, found->second, false};
    }
    symbol.scopeId = current_->id;
    symbols_.push_back(std::move(symbol));
    Symbol* inserted = &symbols_.back();
    current_->symbols.emplace(inserted->name, inserted);
    return DeclarationResult{inserted, nullptr, true};
}

Symbol* SymbolTable::lookupCurrent(const std::string& name) {
    if (!current_) return nullptr;
    const auto found = current_->symbols.find(name);
    return found == current_->symbols.end() ? nullptr : found->second;
}

const Symbol* SymbolTable::lookupCurrent(const std::string& name) const {
    if (!current_) return nullptr;
    const auto found = current_->symbols.find(name);
    return found == current_->symbols.end() ? nullptr : found->second;
}

Symbol* SymbolTable::lookup(const std::string& name) {
    for (Scope* scope = current_; scope; scope = scope->parent) {
        const auto found = scope->symbols.find(name);
        if (found != scope->symbols.end()) return found->second;
    }
    return nullptr;
}

const Symbol* SymbolTable::lookup(const std::string& name) const {
    for (const Scope* scope = current_; scope; scope = scope->parent) {
        const auto found = scope->symbols.find(name);
        if (found != scope->symbols.end()) return found->second;
    }
    return nullptr;
}

Scope& SymbolTable::currentScope() {
    if (!current_) throw std::logic_error("symbol table has no active scope");
    return *current_;
}

const Scope& SymbolTable::currentScope() const {
    if (!current_) throw std::logic_error("symbol table has no active scope");
    return *current_;
}

const char* symbolCategoryName(SymbolCategory category) {
    switch (category) {
    case SymbolCategory::Variable: return "Variable";
    case SymbolCategory::Function: return "Function";
    case SymbolCategory::Parameter: return "Parameter";
    }
    return "Unknown";
}

void printSymbolTable(const SymbolTable& table, std::ostream& output) {
    output << "SYMBOL TABLE\n\n"
           << std::left << std::setw(20) << "Name"
           << std::setw(14) << "Category"
           << std::setw(24) << "Type"
           << std::setw(20) << "Scope"
           << "Declaration\n"
           << std::string(86, '-') << '\n';

    for (const auto& symbol : table.symbols()) {
        std::string displayType = typeName(symbol.type);
        if (symbol.category == SymbolCategory::Function) {
            displayType = typeName(symbol.returnType) + "(";
            for (std::size_t i = 0; i < symbol.parameterTypes.size(); ++i) {
                if (i != 0) displayType += ", ";
                displayType += typeName(symbol.parameterTypes[i]);
            }
            displayType += ")";
        }
        output << std::left << std::setw(20) << symbol.name
               << std::setw(14) << symbolCategoryName(symbol.category)
               << std::setw(24) << displayType;
        if (symbol.scopeId < table.scopes().size()) {
            output << std::setw(20) << table.scopes()[symbol.scopeId]->displayName();
        } else {
            output << std::setw(20) << "Unknown";
        }
        output << symbol.declarationLocation.line << ':'
               << symbol.declarationLocation.column << '\n';
    }
}

} // namespace optiq::cpp

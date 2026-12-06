#include "optiq/cpp/tac.hpp"

#include <algorithm>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <utility>

#include "optiq/cpp/ast.hpp"
#include "optiq/cpp/symbol_table.hpp"

namespace optiq::cpp {
namespace {

Operand named(OperandKind kind, std::string value, std::size_t scope = 0,
              Type type = Type::errorType()) {
    return Operand{kind, std::move(value), scope, type};
}

class Generator {
public:
    Generator(const SymbolTable& symbols) : symbols_(symbols) {
        if (!symbols.scopes().empty()) scope_ = symbols.scopes().front().get();
    }

    TacProgram run(const ProgramNode& program) {
        for (const auto& item : program.declarations) {
            if (item && item->kind == NodeKind::VariableDeclaration)
                statement(static_cast<const VariableDeclarationNode&>(*item));
        }
        for (const auto& item : program.declarations) {
            if (item && item->kind == NodeKind::FunctionDefinition)
                function(static_cast<const FunctionDefinitionNode&>(*item));
        }
        return std::move(program_);
    }

private:
    const SymbolTable& symbols_;
    const Scope* scope_ = nullptr;
    TacProgram program_;
    std::size_t temp_ = 0, label_ = 0, childCursor_ = 0;
    struct Loop { std::string breakLabel, continueLabel; };
    std::vector<Loop> loops_;

    Operand temp(Type type = Type::errorType()) { return named(OperandKind::Temporary, "t" + std::to_string(++temp_), 0, type); }
    Operand label() { return named(OperandKind::Label, "L" + std::to_string(++label_)); }
    void emit(TacInstruction instruction) { program_.instructions.push_back(std::move(instruction)); }
    void mark(const Operand& value) { TacInstruction i; i.kind=TacInstructionKind::Label; i.result=value; emit(std::move(i)); }
    void jump(const Operand& value) { TacInstruction i; i.kind=TacInstructionKind::Jump; i.result=value; emit(std::move(i)); }

    const Scope* childScope(ScopeKind kind, const std::string& name = {}) {
        const auto& scopes = symbols_.scopes();
        for (std::size_t i = childCursor_; i < scopes.size(); ++i) {
            const Scope* candidate = scopes[i].get();
            if (candidate->parent == scope_ && candidate->kind == kind &&
                (kind != ScopeKind::Function || candidate->name == name)) {
                childCursor_ = i + 1;
                return candidate;
            }
        }
        for (const auto& candidate : scopes)
            if (candidate->parent == scope_ && candidate->kind == kind &&
                (kind != ScopeKind::Function || candidate->name == name)) return candidate.get();
        return scope_;
    }
    const Symbol* lookup(const std::string& name) const {
        for (auto current = scope_; current; current = current->parent) {
            const auto found = current->symbols.find(name);
            if (found != current->symbols.end()) return found->second;
        }
        return nullptr;
    }
    Operand variable(const std::string& name) const {
        const Symbol* symbol = lookup(name);
        return named(OperandKind::Variable, name, symbol ? symbol->scopeId : 0,
                     symbol ? symbol->type : Type::errorType());
    }
    Operand literal(const LiteralNode& node) const {
        Type type = Type::errorType();
        switch(node.literalKind) {
        case LiteralKind::Integer: type=Type::intType(); break;
        case LiteralKind::Floating: type=!node.value.empty() && (node.value.back()=='f'||node.value.back()=='F') ? Type::floatType() : Type::doubleType(); break;
        case LiteralKind::Character: type=Type::charType(); break;
        case LiteralKind::String: type=Type::stringType(); break;
        case LiteralKind::Boolean: type=Type::boolType(); break;
        }
        return named(OperandKind::Literal, node.value, 0, type);
    }
    Type expressionType(const Node& node) const {
        switch(node.kind) {
        case NodeKind::Identifier: { const auto* s=lookup(static_cast<const IdentifierNode&>(node).name); return s?s->type:Type::errorType(); }
        case NodeKind::Literal: return literal(static_cast<const LiteralNode&>(node)).type;
        case NodeKind::FunctionCall: { const auto& c=static_cast<const FunctionCallNode&>(node); const auto* id=dynamic_cast<const IdentifierNode*>(c.callee.get()); const auto* s=id?lookup(id->name):nullptr; return s?s->returnType:Type::errorType(); }
        case NodeKind::AssignmentExpression: return expressionType(*static_cast<const AssignmentExpressionNode&>(node).target);
        case NodeKind::UnaryExpression: { const auto& u=static_cast<const UnaryExpressionNode&>(node); const Type t=expressionType(*u.operand); if(u.operation=="!") return Type::boolType(); if(u.operation=="~") return Type::intType(); if(u.operation=="++"||u.operation=="--") return t; return t==Type::charType()?Type::intType():t; }
        case NodeKind::BinaryExpression: { const auto& b=static_cast<const BinaryExpressionNode&>(node); const auto l=expressionType(*b.left), r=expressionType(*b.right); if(b.operation=="=="||b.operation=="!="||b.operation=="<"||b.operation==">"||b.operation=="<="||b.operation==">="||b.operation=="&&"||b.operation=="||") return Type::boolType(); return numericPromotion(l,r); }
        default: return Type::errorType();
        }
    }
    Operand expression(const Node& node) {
        switch (node.kind) {
        case NodeKind::Identifier:
            return variable(static_cast<const IdentifierNode&>(node).name);
        case NodeKind::Literal:
            return literal(static_cast<const LiteralNode&>(node));
        case NodeKind::BinaryExpression: {
            const auto& n = static_cast<const BinaryExpressionNode&>(node);
            if (n.operation == "&&" || n.operation == "||") {
                auto result=temp(Type::boolType()), shortCircuit=label(), done=label();
                auto left=expression(*n.left);
                TacInstruction branch; branch.kind=n.operation=="&&"?TacInstructionKind::BranchFalse:TacInstructionKind::BranchTrue;
                branch.first=left; branch.result=shortCircuit; emit(std::move(branch));
                auto right=expression(*n.right);
                TacInstruction second; second.kind=n.operation=="&&"?TacInstructionKind::BranchFalse:TacInstructionKind::BranchTrue;
                second.first=right; second.result=shortCircuit; emit(std::move(second));
                TacInstruction value; value.kind=TacInstructionKind::Assign; value.result=result;
                value.first=named(OperandKind::Literal,n.operation=="&&"?"true":"false",0,Type::boolType()); emit(std::move(value));
                jump(done); mark(shortCircuit);
                TacInstruction alternate; alternate.kind=TacInstructionKind::Assign; alternate.result=result;
                alternate.first=named(OperandKind::Literal,n.operation=="&&"?"false":"true",0,Type::boolType()); emit(std::move(alternate));
                mark(done); return result;
            }
            auto left = expression(*n.left), right = expression(*n.right), result = temp(expressionType(node));
            TacInstruction i; i.kind=TacInstructionKind::Binary; i.result=result;
            i.first=left; i.second=right; i.operation=n.operation; emit(std::move(i)); return result;
        }
        case NodeKind::UnaryExpression: {
            const auto& n = static_cast<const UnaryExpressionNode&>(node);
            if (n.operation == "++" || n.operation == "--") {
                const auto& id = static_cast<const IdentifierNode&>(*n.operand);
                auto target = variable(id.name);
                std::optional<Operand> old;
                if (!n.prefix) { old=temp(target.type); TacInstruction save; save.kind=TacInstructionKind::Assign; save.result=*old; save.first=target; emit(std::move(save)); }
                auto one=named(OperandKind::Literal,"1",0,Type::intType());
                TacInstruction update; update.kind=TacInstructionKind::Binary; update.result=target;
                update.first=target; update.second=one; update.operation=n.operation=="++"?"+":"-"; emit(std::move(update));
                return old ? *old : target;
            }
            auto operand=expression(*n.operand), result=temp(expressionType(node));
            TacInstruction i; i.kind=TacInstructionKind::Unary; i.result=result; i.first=operand; i.operation=n.operation; emit(std::move(i)); return result;
        }
        case NodeKind::AssignmentExpression: {
            const auto& n=static_cast<const AssignmentExpressionNode&>(node);
            const auto& id=static_cast<const IdentifierNode&>(*n.target); auto target=variable(id.name);
            auto value=expression(*n.value);
            if (n.operation != "=") { auto computed=temp(target.type); TacInstruction op; op.kind=TacInstructionKind::Binary; op.result=computed; op.first=target; op.second=value; op.operation=n.operation.substr(0,1); emit(std::move(op)); value=computed; }
            TacInstruction i; i.kind=TacInstructionKind::Assign; i.result=target; i.first=value; emit(std::move(i)); return target;
        }
        case NodeKind::FunctionCall: {
            const auto& n=static_cast<const FunctionCallNode&>(node);
            const auto& callee=static_cast<const IdentifierNode&>(*n.callee);
            std::vector<Operand> arguments; arguments.reserve(n.arguments.size());
            for (const auto& arg:n.arguments) arguments.push_back(expression(*arg));
            for (const auto& arg:arguments) { TacInstruction p; p.kind=TacInstructionKind::Parameter; p.first=arg; emit(std::move(p)); }
            const Symbol* symbol=lookup(callee.name); std::optional<Operand> result;
            if (!symbol || !symbol->returnType.isVoid()) result=temp(symbol?symbol->returnType:Type::errorType());
            TacInstruction call; call.kind=TacInstructionKind::Call; call.result=result;
            call.function=callee.name; call.argumentCount=n.arguments.size(); emit(std::move(call));
            return result ? *result : named(OperandKind::Literal,"void");
        }
        default: throw std::logic_error("unsupported TAC expression node");
        }
    }
    void block(const BlockStatementNode& n, bool enter=true) {
        const Scope* previous=scope_; const auto previousCursor=childCursor_;
        if (enter) scope_=childScope(ScopeKind::Block);
        for (const auto& s:n.statements) if(s) statement(*s);
        scope_=previous;
        if (enter) childCursor_=std::max(childCursor_, previousCursor);
    }
    void statement(const Node& node) {
        switch(node.kind) {
        case NodeKind::VariableDeclaration: {
            const auto& n=static_cast<const VariableDeclarationNode&>(node); auto dest=variable(n.name);
            TacInstruction d; d.kind=TacInstructionKind::Declare; d.result=dest; d.type=typeFromName(n.typeName); emit(std::move(d));
            if(n.initializer) { TacInstruction a; a.kind=TacInstructionKind::Assign; a.result=dest; a.first=expression(*n.initializer); emit(std::move(a)); } break;
        }
        case NodeKind::BlockStatement: block(static_cast<const BlockStatementNode&>(node)); break;
        case NodeKind::ExpressionStatement: { const auto& n=static_cast<const ExpressionStatementNode&>(node); if(n.expression) expression(*n.expression); break; }
        case NodeKind::EmptyStatement: case NodeKind::Preprocessor: case NodeKind::UsingNamespace: break;
        case NodeKind::IfStatement: {
            const auto& n=static_cast<const IfStatementNode&>(node); auto otherwise=label(), done=label(); auto cond=expression(*n.condition);
            TacInstruction branch; branch.kind=TacInstructionKind::BranchFalse; branch.first=cond; branch.result=otherwise; emit(std::move(branch));
            if(n.thenBranch) statement(*n.thenBranch);
            if(n.elseBranch) { jump(done); mark(otherwise); statement(*n.elseBranch); mark(done); } else mark(otherwise); break;
        }
        case NodeKind::WhileStatement: {
            const auto& n=static_cast<const WhileStatementNode&>(node); auto start=label(), end=label(); mark(start);
            auto cond=expression(*n.condition); TacInstruction br; br.kind=TacInstructionKind::BranchFalse; br.first=cond; br.result=end; emit(std::move(br));
            loops_.push_back({end.value,start.value}); if(n.body) statement(*n.body); loops_.pop_back(); jump(start); mark(end); break;
        }
        case NodeKind::ForStatement: {
            const auto& n=static_cast<const ForStatementNode&>(node); const Scope* prev=scope_; scope_=childScope(ScopeKind::Block);
            if(n.initialization) statement(*n.initialization); auto start=label(), update=label(), end=label(); mark(start);
            if(n.condition) { auto cond=expression(*n.condition); TacInstruction br; br.kind=TacInstructionKind::BranchFalse; br.first=cond; br.result=end; emit(std::move(br)); }
            loops_.push_back({end.value,update.value}); if(n.body) statement(*n.body); loops_.pop_back(); mark(update);
            if(n.update) expression(*n.update); jump(start); mark(end); scope_=prev; break;
        }
        case NodeKind::DoWhileStatement: {
            const auto& n=static_cast<const DoWhileStatementNode&>(node); auto start=label(), test=label(), end=label(); mark(start);
            loops_.push_back({end.value,test.value}); if(n.body) statement(*n.body); loops_.pop_back(); mark(test);
            auto cond=expression(*n.condition); TacInstruction br; br.kind=TacInstructionKind::BranchFalse; br.first=cond; br.result=end; emit(std::move(br)); jump(start); mark(end); break;
        }
        case NodeKind::BreakStatement: jump(named(OperandKind::Label,loops_.back().breakLabel)); break;
        case NodeKind::ContinueStatement: jump(named(OperandKind::Label,loops_.back().continueLabel)); break;
        case NodeKind::ReturnStatement: { const auto& n=static_cast<const ReturnStatementNode&>(node); TacInstruction r; r.kind=TacInstructionKind::Return; if(n.expression) r.first=expression(*n.expression); emit(std::move(r)); break; }
        case NodeKind::StreamOutput: { const auto& n=static_cast<const StreamOutputNode&>(node); for(const auto& v:n.values) { if(v && v->kind==NodeKind::Identifier && (static_cast<const IdentifierNode&>(*v).name=="endl"||static_cast<const IdentifierNode&>(*v).name=="std::endl")) continue; TacInstruction w; w.kind=TacInstructionKind::Write; if(v) w.first=expression(*v); emit(std::move(w)); } break; }
        case NodeKind::StreamInput: { const auto& n=static_cast<const StreamInputNode&>(node); for(const auto& v:n.targets) { TacInstruction r; r.kind=TacInstructionKind::Read; if(v) r.result=variable(static_cast<const IdentifierNode&>(*v).name); emit(std::move(r)); } break; }
        case NodeKind::ErrorStatement: throw std::logic_error("cannot generate TAC for recovered syntax errors");
        default: throw std::logic_error("unsupported TAC statement node");
        }
    }
    void function(const FunctionDefinitionNode& n) {
        const Scope* previous=scope_; scope_=childScope(ScopeKind::Function,n.name);
        TacInstruction begin; begin.kind=TacInstructionKind::FunctionBegin; begin.function=n.name; begin.type=typeFromName(n.returnType); emit(std::move(begin));
        for(const auto& p:n.parameters) { const auto& param=static_cast<const ParameterNode&>(*p); TacInstruction d; d.kind=TacInstructionKind::Declare; d.result=variable(param.name); d.type=typeFromName(param.typeName); d.operation="parameter"; emit(std::move(d)); }
        if(n.body && n.body->kind==NodeKind::BlockStatement) block(static_cast<const BlockStatementNode&>(*n.body),false); else if(n.body) statement(*n.body);
        TacInstruction end; end.kind=TacInstructionKind::FunctionEnd; end.function=n.name; emit(std::move(end)); scope_=previous;
    }
};

std::string operandText(const Operand& op) {
    switch(op.kind) {
    case OperandKind::Variable: return op.value+"@"+std::to_string(op.scopeId);
    case OperandKind::Temporary: return op.value;
    case OperandKind::Label: return op.value;
    case OperandKind::Function: return op.value;
    case OperandKind::Literal: return op.value;
    }
    return op.value;
}
}

TacProgram generateTac(const ProgramNode& program, const SymbolTable& symbols) { return Generator(symbols).run(program); }

void printTac(const TacProgram& program, std::ostream& out) {
    for(const auto& i:program.instructions) {
        const auto a=i.first ? operandText(*i.first) : std::string{};
        const auto b=i.second ? operandText(*i.second) : std::string{};
        const auto r=i.result ? operandText(*i.result) : std::string{};
        switch(i.kind) {
        case TacInstructionKind::FunctionBegin: out<<"function "<<i.function<<" begin\n"; break;
        case TacInstructionKind::FunctionEnd: out<<"function "<<i.function<<" end\n"; break;
        case TacInstructionKind::Declare: out<<"declare "<<typeName(i.type)<<' '<<r<<(i.operation=="parameter"?" [parameter]":"")<<'\n'; break;
        case TacInstructionKind::Assign: out<<r<<" = "<<a<<'\n'; break;
        case TacInstructionKind::Unary: out<<r<<" = "<<i.operation<<a<<'\n'; break;
        case TacInstructionKind::Binary: out<<r<<" = "<<a<<' '<<i.operation<<' '<<b<<'\n'; break;
        case TacInstructionKind::Label: out<<r<<":\n"; break;
        case TacInstructionKind::Jump: out<<"goto "<<r<<'\n'; break;
        case TacInstructionKind::BranchFalse: out<<"ifFalse "<<a<<" goto "<<r<<'\n'; break;
        case TacInstructionKind::BranchTrue: out<<"ifTrue "<<a<<" goto "<<r<<'\n'; break;
        case TacInstructionKind::Parameter: out<<"param "<<a<<'\n'; break;
        case TacInstructionKind::Call: if(i.result) out<<r<<" = "; out<<"call "<<i.function<<", "<<i.argumentCount<<'\n'; break;
        case TacInstructionKind::Return: out<<"return"<<(i.first?" "+a:"")<<'\n'; break;
        case TacInstructionKind::Read: out<<"read "<<r<<'\n'; break;
        case TacInstructionKind::Write: out<<"write "<<a<<'\n'; break;
        }
    }
}
std::string tacToString(const TacProgram& program) { std::ostringstream out; printTac(program,out); return out.str(); }
} // namespace optiq::cpp

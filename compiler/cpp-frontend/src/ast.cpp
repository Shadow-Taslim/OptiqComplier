#include "optiq/cpp/ast.hpp"

namespace optiq::cpp {

#define OPTIQ_ACCEPT(Type) \
    void Type::accept(ASTVisitor& visitor) const { visitor.visit(*this); }

OPTIQ_ACCEPT(ProgramNode)
OPTIQ_ACCEPT(FunctionDeclarationNode)
OPTIQ_ACCEPT(FunctionDefinitionNode)
OPTIQ_ACCEPT(ParameterNode)
OPTIQ_ACCEPT(VariableDeclarationNode)
OPTIQ_ACCEPT(BlockStatementNode)
OPTIQ_ACCEPT(ExpressionStatementNode)
OPTIQ_ACCEPT(EmptyStatementNode)
OPTIQ_ACCEPT(ErrorStatementNode)
OPTIQ_ACCEPT(IfStatementNode)
OPTIQ_ACCEPT(WhileStatementNode)
OPTIQ_ACCEPT(ForStatementNode)
OPTIQ_ACCEPT(DoWhileStatementNode)
OPTIQ_ACCEPT(ReturnStatementNode)
OPTIQ_ACCEPT(BreakStatementNode)
OPTIQ_ACCEPT(ContinueStatementNode)
OPTIQ_ACCEPT(AssignmentExpressionNode)
OPTIQ_ACCEPT(BinaryExpressionNode)
OPTIQ_ACCEPT(UnaryExpressionNode)
OPTIQ_ACCEPT(FunctionCallNode)
OPTIQ_ACCEPT(IdentifierNode)
OPTIQ_ACCEPT(LiteralNode)
OPTIQ_ACCEPT(StreamOutputNode)
OPTIQ_ACCEPT(StreamInputNode)
OPTIQ_ACCEPT(PreprocessorNode)
OPTIQ_ACCEPT(UsingNamespaceNode)

#undef OPTIQ_ACCEPT

const char* nodeKindName(NodeKind kind) {
    switch (kind) {
    case NodeKind::Program: return "Program";
    case NodeKind::FunctionDeclaration: return "FunctionDeclaration";
    case NodeKind::FunctionDefinition: return "FunctionDefinition";
    case NodeKind::Parameter: return "Parameter";
    case NodeKind::VariableDeclaration: return "VariableDeclaration";
    case NodeKind::BlockStatement: return "BlockStatement";
    case NodeKind::IfStatement: return "IfStatement";
    case NodeKind::WhileStatement: return "WhileStatement";
    case NodeKind::ForStatement: return "ForStatement";
    case NodeKind::DoWhileStatement: return "DoWhileStatement";
    case NodeKind::ReturnStatement: return "ReturnStatement";
    case NodeKind::BreakStatement: return "BreakStatement";
    case NodeKind::ContinueStatement: return "ContinueStatement";
    case NodeKind::ExpressionStatement: return "ExpressionStatement";
    case NodeKind::EmptyStatement: return "EmptyStatement";
    case NodeKind::ErrorStatement: return "ErrorStatement";
    case NodeKind::AssignmentExpression: return "AssignmentExpression";
    case NodeKind::BinaryExpression: return "BinaryExpression";
    case NodeKind::UnaryExpression: return "UnaryExpression";
    case NodeKind::FunctionCall: return "FunctionCall";
    case NodeKind::Identifier: return "Identifier";
    case NodeKind::Literal: return "Literal";
    case NodeKind::StreamOutput: return "StreamOutput";
    case NodeKind::StreamInput: return "StreamInput";
    case NodeKind::Preprocessor: return "Preprocessor";
    case NodeKind::UsingNamespace: return "UsingNamespace";
    }
    return "Unknown";
}

const char* literalKindName(LiteralKind kind) {
    switch (kind) {
    case LiteralKind::Integer: return "integer";
    case LiteralKind::Floating: return "floating";
    case LiteralKind::Character: return "character";
    case LiteralKind::String: return "string";
    case LiteralKind::Boolean: return "boolean";
    }
    return "unknown";
}

namespace {

void filenameList(NodeList& nodes, const std::string& filename) {
    for (auto& node : nodes) {
        if (node) setSourceFilename(*node, filename);
    }
}

void filenameChild(NodePtr& node, const std::string& filename) {
    if (node) setSourceFilename(*node, filename);
}

} // namespace

void setSourceFilename(Node& root, const std::string& filename) {
    root.location.filename = filename;
    switch (root.kind) {
    case NodeKind::Program:
        filenameList(static_cast<ProgramNode&>(root).declarations, filename);
        break;
    case NodeKind::FunctionDeclaration:
        filenameList(static_cast<FunctionDeclarationNode&>(root).parameters, filename);
        break;
    case NodeKind::FunctionDefinition: {
        auto& node = static_cast<FunctionDefinitionNode&>(root);
        filenameList(node.parameters, filename);
        filenameChild(node.body, filename);
        break;
    }
    case NodeKind::VariableDeclaration:
        filenameChild(static_cast<VariableDeclarationNode&>(root).initializer, filename);
        break;
    case NodeKind::BlockStatement:
        filenameList(static_cast<BlockStatementNode&>(root).statements, filename);
        break;
    case NodeKind::ExpressionStatement:
        filenameChild(static_cast<ExpressionStatementNode&>(root).expression, filename);
        break;
    case NodeKind::IfStatement: {
        auto& node = static_cast<IfStatementNode&>(root);
        filenameChild(node.condition, filename);
        filenameChild(node.thenBranch, filename);
        filenameChild(node.elseBranch, filename);
        break;
    }
    case NodeKind::WhileStatement: {
        auto& node = static_cast<WhileStatementNode&>(root);
        filenameChild(node.condition, filename);
        filenameChild(node.body, filename);
        break;
    }
    case NodeKind::ForStatement: {
        auto& node = static_cast<ForStatementNode&>(root);
        filenameChild(node.initialization, filename);
        filenameChild(node.condition, filename);
        filenameChild(node.update, filename);
        filenameChild(node.body, filename);
        break;
    }
    case NodeKind::DoWhileStatement: {
        auto& node = static_cast<DoWhileStatementNode&>(root);
        filenameChild(node.body, filename);
        filenameChild(node.condition, filename);
        break;
    }
    case NodeKind::ReturnStatement:
        filenameChild(static_cast<ReturnStatementNode&>(root).expression, filename);
        break;
    case NodeKind::AssignmentExpression: {
        auto& node = static_cast<AssignmentExpressionNode&>(root);
        filenameChild(node.target, filename);
        filenameChild(node.value, filename);
        break;
    }
    case NodeKind::BinaryExpression: {
        auto& node = static_cast<BinaryExpressionNode&>(root);
        filenameChild(node.left, filename);
        filenameChild(node.right, filename);
        break;
    }
    case NodeKind::UnaryExpression:
        filenameChild(static_cast<UnaryExpressionNode&>(root).operand, filename);
        break;
    case NodeKind::FunctionCall: {
        auto& node = static_cast<FunctionCallNode&>(root);
        filenameChild(node.callee, filename);
        filenameList(node.arguments, filename);
        break;
    }
    case NodeKind::StreamOutput:
        filenameList(static_cast<StreamOutputNode&>(root).values, filename);
        break;
    case NodeKind::StreamInput:
        filenameList(static_cast<StreamInputNode&>(root).targets, filename);
        break;
    case NodeKind::Parameter:
    case NodeKind::EmptyStatement:
    case NodeKind::ErrorStatement:
    case NodeKind::BreakStatement:
    case NodeKind::ContinueStatement:
    case NodeKind::Identifier:
    case NodeKind::Literal:
    case NodeKind::Preprocessor:
    case NodeKind::UsingNamespace:
        break;
    }
}

} // namespace optiq::cpp

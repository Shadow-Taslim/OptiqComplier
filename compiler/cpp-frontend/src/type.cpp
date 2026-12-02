#include "optiq/cpp/type.hpp"

namespace optiq::cpp {

Type typeFromName(const std::string& name) {
    if (name == "int") return Type::intType();
    if (name == "float") return Type::floatType();
    if (name == "double") return Type::doubleType();
    if (name == "char") return Type::charType();
    if (name == "bool") return Type::boolType();
    if (name == "void") return Type::voidType();
    return Type::errorType();
}

std::string typeName(Type type) {
    switch (type.kind()) {
    case TypeKind::Int: return "int";
    case TypeKind::Float: return "float";
    case TypeKind::Double: return "double";
    case TypeKind::Char: return "char";
    case TypeKind::Bool: return "bool";
    case TypeKind::Void: return "void";
    case TypeKind::String: return "string";
    case TypeKind::Error: return "<error>";
    }
    return "<error>";
}

bool canAssign(Type destination, Type source) {
    if (destination.isError() || source.isError()) return false;
    if (destination == source) return true;
    if (destination == Type::intType()) return source == Type::charType();
    if (destination == Type::floatType()) {
        return source == Type::charType() || source == Type::intType();
    }
    if (destination == Type::doubleType()) {
        return source == Type::charType() || source == Type::intType() ||
               source == Type::floatType();
    }
    return false;
}

Type numericPromotion(Type left, Type right) {
    if (!left.isNumeric() || !right.isNumeric()) return Type::errorType();
    if (left == Type::doubleType() || right == Type::doubleType()) return Type::doubleType();
    if (left == Type::floatType() || right == Type::floatType()) return Type::floatType();
    return Type::intType();
}

} // namespace optiq::cpp

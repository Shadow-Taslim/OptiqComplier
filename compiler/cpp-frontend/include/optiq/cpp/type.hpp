#pragma once

#include <string>

namespace optiq::cpp {

enum class TypeKind { Int, Float, Double, Char, Bool, Void, String, Error };

class Type {
public:
    constexpr Type(TypeKind kind = TypeKind::Error) : kind_(kind) {}

    static constexpr Type intType() { return Type(TypeKind::Int); }
    static constexpr Type floatType() { return Type(TypeKind::Float); }
    static constexpr Type doubleType() { return Type(TypeKind::Double); }
    static constexpr Type charType() { return Type(TypeKind::Char); }
    static constexpr Type boolType() { return Type(TypeKind::Bool); }
    static constexpr Type voidType() { return Type(TypeKind::Void); }
    static constexpr Type stringType() { return Type(TypeKind::String); }
    static constexpr Type errorType() { return Type(TypeKind::Error); }

    constexpr TypeKind kind() const { return kind_; }
    constexpr bool isError() const { return kind_ == TypeKind::Error; }
    constexpr bool isVoid() const { return kind_ == TypeKind::Void; }
    constexpr bool isNumeric() const {
        return kind_ == TypeKind::Int || kind_ == TypeKind::Float ||
               kind_ == TypeKind::Double || kind_ == TypeKind::Char;
    }
    constexpr bool isIntegral() const {
        return kind_ == TypeKind::Int || kind_ == TypeKind::Char;
    }
    constexpr bool isScalar() const { return isNumeric() || kind_ == TypeKind::Bool; }

    friend constexpr bool operator==(Type left, Type right) {
        return left.kind_ == right.kind_;
    }
    friend constexpr bool operator!=(Type left, Type right) { return !(left == right); }

private:
    TypeKind kind_;
};

Type typeFromName(const std::string& name);
std::string typeName(Type type);

// Explicit subset conversions: identity and safe numeric widening are implicit.
// Narrowing, boolean/numeric, string, and void conversions are rejected.
bool canAssign(Type destination, Type source);
Type numericPromotion(Type left, Type right);

} // namespace optiq::cpp

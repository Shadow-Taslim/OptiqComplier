#include "optiq/cpp/backend.hpp"

#include <algorithm>
#include <charconv>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <map>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <vector>

namespace optiq::cpp {
namespace {

std::string key(const Operand& value) {
    if (value.kind == OperandKind::Variable)
        return "v:" + std::to_string(value.scopeId) + ":" + value.value;
    if (value.kind == OperandKind::Temporary) return "t:" + value.value;
    throw std::runtime_error("backend: operand is not a variable or temporary");
}

std::string asmIdentifier(const std::string& value) {
    std::ostringstream out;
    for (unsigned char ch : value) {
        if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9') || ch == '_') out << static_cast<char>(ch);
        else out << '_' << std::hex << std::setw(2) << std::setfill('0')
                 << static_cast<unsigned>(ch) << std::dec;
    }
    return out.str();
}

std::string hexLabel(const std::string& value) {
    std::ostringstream out;
    for (unsigned char ch : value)
        out << std::hex << std::setw(2) << std::setfill('0') << static_cast<unsigned>(ch);
    return out.str();
}

std::vector<unsigned char> decodeQuoted(const std::string& value, char quote) {
    if (value.size() < 2 || value.front() != quote || value.back() != quote)
        throw std::runtime_error("backend: malformed quoted literal '" + value + "'");
    std::vector<unsigned char> bytes;
    for (std::size_t i = 1; i + 1 < value.size(); ++i) {
        unsigned char ch = static_cast<unsigned char>(value[i]);
        if (ch == '\\') {
            if (++i + 1 >= value.size())
                throw std::runtime_error("backend: malformed escape in literal");
            switch (value[i]) {
            case 'n': ch = '\n'; break;
            case 't': ch = '\t'; break;
            case '\\': ch = '\\'; break;
            case '"': ch = '"'; break;
            case '\'': ch = '\''; break;
            default: throw std::runtime_error("backend: unsupported escape in literal");
            }
        }
        bytes.push_back(ch);
    }
    return bytes;
}

bool isFloat(Type type) { return type == Type::floatType() || type == Type::doubleType(); }
bool isIntLike(Type type) {
    return type == Type::intType() || type == Type::charType() || type == Type::boolType();
}

std::string reg32(const std::string& reg) {
    if (reg == "rax") return "eax";
    if (reg == "rcx") return "ecx";
    if (reg == "rdx") return "edx";
    if (reg == "r8") return "r8d";
    if (reg == "r9") return "r9d";
    return reg;
}
std::string reg64(const std::string& reg) {
    if (reg == "eax") return "rax";
    if (reg == "ecx") return "rcx";
    if (reg == "edx") return "rdx";
    if (reg == "r8d") return "r8";
    if (reg == "r9d") return "r9";
    return reg;
}

std::string scalarFormat(Type type, bool input) {
    if (type == Type::stringType()) return "%s";
    if (type == Type::charType()) return input ? " %c" : "%c";
    if (type == Type::floatType()) return input ? "%f" : "%.9g";
    if (type == Type::doubleType()) return input ? "%lf" : "%.17g";
    if (type == Type::boolType() || type == Type::intType()) return input ? "%d" : "%d";
    throw std::runtime_error("backend: unsupported I/O type " + typeName(type));
}

struct Frame {
    std::map<std::string, int> offsets;
    std::map<std::string, Type> types;
    std::size_t localBytes = 0;
    std::size_t outgoingBytes = 32;
    std::size_t frameBytes = 48;
    Type returnType = Type::voidType();
    std::string name;
    std::vector<Type> parameterTypes;
};

class Emitter {
public:
    explicit Emitter(const TacProgram& program) : code_(program) {
        indexProgram();
        foldGlobalInitializers();
    }

    std::string run(const BackendOptions& options) {
        sourceName_ = options.sourceName;
        emitPreamble();
        emitLiteralPool();
        emitGlobals();
        emitInitializer();
        for (const auto& frame : frames_) emitFunction(frame);
        return out_.str();
    }

private:
    const TacProgram& code_;
    std::ostringstream out_;
    std::string sourceName_;
    std::vector<Frame> frames_;
    std::vector<TacInstruction> globalInit_;
    std::map<std::string, std::vector<unsigned char>> strings_;
    std::map<std::string, std::string> floats_;
    std::map<std::string, Type> globals_;
    std::map<std::string, Operand> constantGlobals_;
    std::unordered_map<std::string, std::size_t> functionIndex_;
    std::size_t active_ = 0;
    std::vector<Operand> pendingArguments_;

    static std::string stringLabel(const std::string& value) {
        return ".Lstr_" + hexLabel(value);
    }
    static std::string floatLabel(const std::string& value) {
        return ".Lflt_" + hexLabel(value);
    }
    static std::string globalLabel(const Operand& value) {
        return "__optiq_global_" + std::to_string(value.scopeId) + "_" + asmIdentifier(value.value);
    }
    static std::string functionLabel(const std::string& value) {
        if (value == "main" || value.rfind(".Loptiq_", 0) == 0) return value;
        return "__optiq_fn_" + hexLabel(value);
    }
    static std::string localKey(const Operand& value) { return key(value); }
    static bool validAssemblerName(const std::string& value) {
        if (value.empty()) return false;
        const auto first = static_cast<unsigned char>(value.front());
        if (!((first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z') || first == '_' || first == '.' || first == '$')) return false;
        for (unsigned char ch : value)
            if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                  (ch >= '0' && ch <= '9') || ch == '_' || ch == '.' || ch == '$')) return false;
        return true;
    }
    static void requireLabel(const Operand& operand) {
        if (operand.kind != OperandKind::Label || !validAssemblerName(operand.value))
            throw std::runtime_error("backend: malformed TAC branch label");
    }
    Frame& frame() { return frames_.at(active_); }

    void indexOperand(const Operand& op, Frame* current) {
        if (op.kind == OperandKind::Literal) {
            if (op.type == Type::stringType()) strings_.emplace(op.value, decodeQuoted(op.value, '"'));
            if (isFloat(op.type)) floats_.emplace(op.value, op.value);
            return;
        }
        if (op.kind == OperandKind::Variable && op.scopeId == 0) {
            auto [it, inserted] = globals_.emplace(globalLabel(op), op.type);
            if (!inserted && it->second != op.type)
                throw std::runtime_error("backend: inconsistent type for global " + op.value);
            return;
        }
        if (!current || (op.kind != OperandKind::Variable && op.kind != OperandKind::Temporary)) return;
        const std::string k = localKey(op);
        if (!current->types.count(k)) {
            current->localBytes += 8;
            current->offsets.emplace(k, static_cast<int>(current->localBytes));
            current->types.emplace(k, op.type);
        } else if (current->types[k].isError() && !op.type.isError()) {
            current->types[k] = op.type;
        } else if (!op.type.isError() && current->types[k] != op.type) {
            throw std::runtime_error("backend: inconsistent types for TAC value " + op.value);
        }
    }

    void indexProgram() {
        Frame* current = nullptr;
        for (const auto& ins : code_.instructions) {
            if (ins.kind == TacInstructionKind::FunctionBegin) {
                if (current) throw std::runtime_error("backend: nested FunctionBegin");
                if (!validAssemblerName(ins.function)) throw std::runtime_error("backend: invalid function symbol");
                frames_.push_back(Frame{});
                current = &frames_.back();
                current->name = ins.function;
                current->returnType = ins.type;
                if (!functionIndex_.emplace(ins.function, frames_.size() - 1).second)
                    throw std::runtime_error("backend: duplicate function '" + ins.function + "'");
                continue;
            }
            if (ins.kind == TacInstructionKind::FunctionEnd) {
                if (!current || current->name != ins.function)
                    throw std::runtime_error("backend: mismatched FunctionEnd");
                current = nullptr;
                continue;
            }
            if (!current) {
                if (ins.kind == TacInstructionKind::Declare) {
                    if (!ins.result || ins.result->kind != OperandKind::Variable || ins.result->scopeId != 0)
                        throw std::runtime_error("backend: malformed global declaration");
                    globals_[globalLabel(*ins.result)] = ins.type;
                    continue;
                }
                if (ins.kind == TacInstructionKind::Assign && ins.result && ins.first &&
                    ins.result->kind == OperandKind::Variable && ins.result->scopeId == 0 &&
                    ins.first->kind == OperandKind::Literal && ins.result->type == ins.first->type) {
                    indexOperand(*ins.first, nullptr);
                    constantGlobals_[globalLabel(*ins.result)] = *ins.first;
                    continue;
                }
                if (ins.kind == TacInstructionKind::Assign || ins.kind == TacInstructionKind::Call ||
                    ins.kind == TacInstructionKind::Unary || ins.kind == TacInstructionKind::Binary ||
                    ins.kind == TacInstructionKind::Read || ins.kind == TacInstructionKind::Write ||
                    ins.kind == TacInstructionKind::Parameter || ins.kind == TacInstructionKind::Label ||
                    ins.kind == TacInstructionKind::Jump || ins.kind == TacInstructionKind::BranchFalse ||
                    ins.kind == TacInstructionKind::BranchTrue)
                    globalInit_.push_back(ins);
                else
                    throw std::runtime_error("backend: unsupported instruction outside a function");
                continue;
            }
            if (ins.kind == TacInstructionKind::Call && !ins.function.empty()) {
                // Calls must resolve to a definition because prototype signatures are not retained in TAC.
                // Defer this check until every function has been indexed.
            }
            if (ins.kind == TacInstructionKind::Declare && ins.operation == "parameter") {
                if (!ins.result) throw std::runtime_error("backend: malformed parameter declaration");
                current->parameterTypes.push_back(ins.result->type);
            }
            if (ins.result) indexOperand(*ins.result, current);
            if (ins.first) indexOperand(*ins.first, current);
            if (ins.second) indexOperand(*ins.second, current);
        }
        if (current) throw std::runtime_error("backend: missing FunctionEnd for " + current->name);
        for (const auto& ins : code_.instructions) {
            if (ins.kind == TacInstructionKind::Call && !functionIndex_.count(ins.function))
                throw std::runtime_error("backend: cannot lower call to '" + ins.function +
                    "': its parameter signature is not present in TAC");
        }
        // Every call can use a fixed 32-byte Win64 shadow area plus stack argument slots.
        current = nullptr;
        std::size_t maxArgs = 0;
        for (const auto& ins : code_.instructions) {
            if (ins.kind == TacInstructionKind::FunctionBegin) { current = &frames_[functionIndex_.at(ins.function)]; maxArgs = 0; }
            else if (ins.kind == TacInstructionKind::FunctionEnd && current) {
                current->outgoingBytes = 32 + (maxArgs > 4 ? (maxArgs - 4) * 8 : 0);
                const std::size_t needed = current->localBytes + current->outgoingBytes;
                current->frameBytes = (needed + 15u) & ~std::size_t(15u);
                if (current->frameBytes < 48) current->frameBytes = 48;
                if (current->frameBytes >= 4096)
                    throw std::runtime_error("backend: stack frame requires Windows stack probing, which is not implemented");
                current = nullptr;
            } else if (current && ins.kind == TacInstructionKind::Call) maxArgs = std::max(maxArgs, ins.argumentCount);
        }
    }

    std::optional<std::int64_t> integerConstant(const Operand& value) const {
        if (value.kind != OperandKind::Literal) return std::nullopt;
        if (value.type == Type::boolType()) return value.value == "true" ? 1 : 0;
        if (value.type == Type::charType()) {
            const auto bytes = decodeQuoted(value.value, '\'');
            if (bytes.size() == 1) return static_cast<std::int8_t>(bytes[0]);
            return std::nullopt;
        }
        if (value.type != Type::intType()) return std::nullopt;
        std::int64_t result = 0;
        const auto parsed = std::from_chars(value.value.data(), value.value.data() + value.value.size(), result);
        if (parsed.ec != std::errc{} || parsed.ptr != value.value.data() + value.value.size()) return std::nullopt;
        return result;
    }

    std::optional<double> floatingConstant(const Operand& value) const {
        if (value.kind != OperandKind::Literal) return std::nullopt;
        if (const auto integer = integerConstant(value)) return static_cast<double>(*integer);
        if (!isFloat(value.type)) return std::nullopt;
        std::string text = value.value;
        if (!text.empty() && (text.back() == 'f' || text.back() == 'F')) text.pop_back();
        char* end = nullptr;
        const double result = std::strtod(text.c_str(), &end);
        if (!end || end != text.c_str() + text.size() || !std::isfinite(result)) return std::nullopt;
        return result;
    }

    Operand foldedLiteral(std::string text, Type type) const {
        return Operand{OperandKind::Literal, std::move(text), 0, type};
    }

    std::optional<Operand> foldGlobalOperation(const TacInstruction& instruction,
                                               const Operand& left,
                                               const std::optional<Operand>& right) const {
        if (!instruction.result) return std::nullopt;
        const auto& op = instruction.operation;
        if (instruction.kind == TacInstructionKind::Unary) {
            if (left.type == Type::boolType() && op == "!")
                return foldedLiteral(left.value == "true" ? "false" : "true", Type::boolType());
            if (const auto integer = integerConstant(left)) {
                std::int64_t result = *integer;
                if (op == "-") {
                    if (*integer == INT64_MIN) return std::nullopt;
                    result = -*integer;
                }
                else if (op == "~") result = ~*integer;
                else if (op != "+") return std::nullopt;
                if (result < INT32_MIN || result > INT32_MAX) return std::nullopt;
                return foldedLiteral(std::to_string(result), instruction.result->type);
            }
            if (isFloat(left.type)) return std::nullopt;
            return std::nullopt;
        }
        if (!right) return std::nullopt;
        const bool comparison = op == "==" || op == "!=" || op == "<" || op == ">" || op == "<=" || op == ">=";
        if (left.type == Type::boolType() && right->type == Type::boolType() &&
            (op == "==" || op == "!=")) {
            const bool equal = left.value == right->value;
            return foldedLiteral((op == "==" ? equal : !equal) ? "true" : "false", Type::boolType());
        }
        if (isFloat(left.type) || isFloat(right->type)) {
            const auto a = floatingConstant(left), b = floatingConstant(*right);
            if (!a || !b) return std::nullopt;
            if (comparison) {
                bool result = false;
                if (op == "==") result = *a == *b;
                else if (op == "!=") result = *a != *b;
                else if (op == "<") result = *a < *b;
                else if (op == ">") result = *a > *b;
                else if (op == "<=") result = *a <= *b;
                else result = *a >= *b;
                return foldedLiteral(result ? "true" : "false", Type::boolType());
            }
            return std::nullopt;
        }
        const auto a = integerConstant(left), b = integerConstant(*right);
        if (!a || !b) return std::nullopt;
        if (comparison) {
            bool result = false;
            if (op == "==") result = *a == *b;
            else if (op == "!=") result = *a != *b;
            else if (op == "<") result = *a < *b;
            else if (op == ">") result = *a > *b;
            else if (op == "<=") result = *a <= *b;
            else result = *a >= *b;
            return foldedLiteral(result ? "true" : "false", Type::boolType());
        }
        if (*a < INT32_MIN || *a > INT32_MAX || *b < INT32_MIN || *b > INT32_MAX)
            return std::nullopt;
        std::int64_t result = 0;
        if (op == "+") result = *a + *b;
        else if (op == "-") result = *a - *b;
        else if (op == "*") result = *a * *b;
        else if (op == "/") {
            if (*b == 0 || (*a == INT64_MIN && *b == -1)) return std::nullopt;
            result = *a / *b;
        }
        else if (op == "%") {
            if (*b == 0 || (*a == INT64_MIN && *b == -1)) return std::nullopt;
            result = *a % *b;
        }
        else if (op == "&") result = *a & *b;
        else if (op == "|") result = *a | *b;
        else if (op == "^") result = *a ^ *b;
        else return std::nullopt;
        if (result < INT32_MIN || result > INT32_MAX) return std::nullopt;
        return foldedLiteral(std::to_string(result), instruction.result->type);
    }

    void foldGlobalInitializers() {
        std::unordered_map<std::string, Operand> constants;
        std::vector<TacInstruction> retained;
        for (auto instruction : globalInit_) {
            if (instruction.kind == TacInstructionKind::Label || instruction.kind == TacInstructionKind::Jump ||
                instruction.kind == TacInstructionKind::BranchFalse || instruction.kind == TacInstructionKind::BranchTrue ||
                instruction.kind == TacInstructionKind::Call || instruction.kind == TacInstructionKind::Read ||
                instruction.kind == TacInstructionKind::Write) {
                constants.clear();
                retained.push_back(std::move(instruction));
                continue;
            }
            auto resolve = [&](const std::optional<Operand>& operand) -> std::optional<Operand> {
                if (!operand) return std::nullopt;
                if (operand->kind == OperandKind::Temporary) {
                    const auto found = constants.find(operand->value);
                    if (found != constants.end()) return found->second;
                }
                if (operand->kind == OperandKind::Literal) return *operand;
                return std::nullopt;
            };
            if ((instruction.kind == TacInstructionKind::Unary || instruction.kind == TacInstructionKind::Binary) &&
                instruction.result && instruction.result->kind == OperandKind::Temporary) {
                const auto left = resolve(instruction.first);
                const auto right = instruction.kind == TacInstructionKind::Binary ? resolve(instruction.second) : std::optional<Operand>{};
                const auto folded = left ? foldGlobalOperation(instruction, *left, right) : std::optional<Operand>{};
                if (folded) { constants[instruction.result->value] = *folded; continue; }
            } else if (instruction.kind == TacInstructionKind::Assign && instruction.result && instruction.first) {
                const auto source = resolve(instruction.first);
                if (instruction.result->kind == OperandKind::Temporary && source) {
                    constants[instruction.result->value] = *source;
                    continue;
                }
                if (instruction.result->kind == OperandKind::Variable && instruction.result->scopeId == 0 &&
                    source && source->type == instruction.result->type) {
                    constantGlobals_[globalLabel(*instruction.result)] = *source;
                    continue;
                }
            }
            if (instruction.result && instruction.result->kind == OperandKind::Temporary)
                constants.erase(instruction.result->value);
            retained.push_back(std::move(instruction));
        }
        globalInit_ = std::move(retained);
    }

    void emitPreamble() {
        out_ << ".intel_syntax noprefix\n.text\n";
        if (!sourceName_.empty()) out_ << "# OptiQ generated x86-64 Windows assembly from " << sourceName_ << "\n";
    }

    void emitLiteralPool() {
        if (!strings_.empty() || !floats_.empty()) out_ << ".section .rdata,\"dr\"\n";
        for (const auto& [literal, bytes] : strings_) {
            out_ << stringLabel(literal) << ":\n";
            for (unsigned char byte : bytes) out_ << "  .byte " << static_cast<unsigned>(byte) << "\n";
            out_ << "  .byte 0\n";
        }
        for (const auto& [literal, spelling] : floats_) {
            std::string number = spelling;
            if (!number.empty() && (number.back() == 'f' || number.back() == 'F')) number.pop_back();
            char* end = nullptr;
            const double value = std::strtod(number.c_str(), &end);
            if (!end || end != number.c_str() + number.size() || !std::isfinite(value))
                throw std::runtime_error("backend: invalid floating literal '" + literal + "'");
            out_ << floatLabel(literal) << ":\n  ." << (spelling.size() && (spelling.back() == 'f' || spelling.back() == 'F') ? "float " : "double ")
                 << std::setprecision(17) << value << "\n";
        }
        emitFormatStrings();
    }

    void emitGlobals() {
        if (globals_.empty()) return;
        const bool hasConstants = !constantGlobals_.empty();
        if (hasConstants) out_ << ".data\n";
        for (const auto& [label, type] : globals_) {
            const auto constant = constantGlobals_.find(label);
            if (constant == constantGlobals_.end()) continue;
            out_ << ".align 8\n" << label << ":\n";
            const Operand& value = constant->second;
            if (type == Type::intType()) {
                std::int64_t number = 0;
                const auto parsed = std::from_chars(value.value.data(), value.value.data() + value.value.size(), number);
                if (parsed.ec != std::errc{} || parsed.ptr != value.value.data() + value.value.size() || number < INT32_MIN || number > INT32_MAX)
                    throw std::runtime_error("backend: unsupported constant global initializer '" + value.value + "'");
                out_ << "  .long " << number << "\n  .zero 4\n";
            } else if (type == Type::boolType()) {
                if (value.value != "true" && value.value != "false") throw std::runtime_error("backend: invalid Boolean global initializer");
                out_ << "  .byte " << (value.value == "true" ? 1 : 0) << "\n  .zero 7\n";
            } else if (type == Type::charType()) {
                const auto bytes = decodeQuoted(value.value, '\'');
                if (bytes.size() != 1) throw std::runtime_error("backend: invalid character global initializer");
                out_ << "  .byte " << static_cast<unsigned>(bytes[0]) << "\n  .zero 7\n";
            } else if (isFloat(type)) {
                std::string number = value.value;
                if (!number.empty() && (number.back() == 'f' || number.back() == 'F')) number.pop_back();
                char* end = nullptr;
                const double parsed = std::strtod(number.c_str(), &end);
                if (!end || end != number.c_str() + number.size() || !std::isfinite(parsed))
                    throw std::runtime_error("backend: invalid floating global initializer");
                out_ << (type == Type::floatType() ? "  .float " : "  .double ") << std::setprecision(17) << parsed << '\n';
                if (type == Type::floatType()) out_ << "  .zero 4\n";
            } else if (type == Type::stringType()) {
                if (value.type != Type::stringType()) throw std::runtime_error("backend: invalid string global initializer");
                out_ << "  .quad " << stringLabel(value.value) << "\n";
            } else throw std::runtime_error("backend: unsupported constant global type " + typeName(type));
        }
        out_ << ".bss\n";
        for (const auto& [label, type] : globals_) {
            (void)type;
            if (!constantGlobals_.count(label)) out_ << ".align 8\n" << label << ":\n  .zero 8\n";
        }
    }

    void emitInitializer() {
        if (globalInit_.empty()) return;
        Frame init;
        init.name = ".Loptiq_global_init";
        init.returnType = Type::voidType();
        for (const auto& ins : globalInit_) {
            if (ins.result) indexOperand(*ins.result, &init);
            if (ins.first) indexOperand(*ins.first, &init);
            if (ins.second) indexOperand(*ins.second, &init);
        }
        std::size_t maxArgs = 0;
        for (const auto& ins : globalInit_) if (ins.kind == TacInstructionKind::Call)
            maxArgs = std::max(maxArgs, ins.argumentCount);
        init.outgoingBytes = 32 + (maxArgs > 4 ? (maxArgs - 4) * 8 : 0);
        init.frameBytes = (init.localBytes + init.outgoingBytes + 15u) & ~std::size_t(15u);
        if (init.frameBytes < 48) init.frameBytes = 48;
        if (init.frameBytes >= 4096)
            throw std::runtime_error("backend: global initializer frame requires Windows stack probing, which is not implemented");
        frames_.push_back(std::move(init));
        active_ = frames_.size() - 1;
        emitFunctionPrologue(frames_.back());
        for (const auto& ins : globalInit_) emitInstruction(ins);
        emitFunctionEpilogue(frames_.back(), true);
        out_ << ".seh_endproc\n";
        frames_.pop_back();
        out_ << ".section .CRT$XCU,\"dr\"\n.align 8\n.quad .Loptiq_global_init\n.text\n";
    }

    int offset(const Operand& op) const {
        const Frame& f = frames_.at(active_);
        const auto found = f.offsets.find(localKey(op));
        if (found == f.offsets.end()) throw std::runtime_error("backend: missing stack slot for " + op.value);
        return found->second;
    }

    void loadInt(const Operand& op, const std::string& reg, Type asType = Type::errorType()) {
        if (!isIntLike(op.type)) throw std::runtime_error("backend: expected an integer, character, or Boolean operand");
        const std::string r32 = reg32(reg);
        if (op.kind == OperandKind::Literal) {
            if (op.type == Type::boolType()) out_ << "  mov " << r32 << ", " << (op.value == "true" ? 1 : 0) << "\n";
            else if (op.type == Type::charType()) {
                auto bytes = decodeQuoted(op.value, '\'');
                if (bytes.size() != 1) throw std::runtime_error("backend: invalid character literal");
                out_ << "  mov " << r32 << ", " << static_cast<int>(static_cast<std::int8_t>(bytes[0])) << "\n";
            } else if (op.type == Type::intType()) {
                std::int64_t parsed = 0;
                const auto result = std::from_chars(op.value.data(), op.value.data() + op.value.size(), parsed);
                if (result.ec != std::errc{} || result.ptr != op.value.data() + op.value.size() ||
                    parsed < INT32_MIN || parsed > INT32_MAX)
                    throw std::runtime_error("backend: integer literal is outside the supported 32-bit range: " + op.value);
                out_ << "  mov " << r32 << ", " << parsed << "\n";
            }
            else throw std::runtime_error("backend: expected integer-like literal");
            return;
        }
        if (op.kind == OperandKind::Variable && op.scopeId == 0) {
            if (op.type == Type::charType()) out_ << "  movsx " << r32 << ", BYTE PTR [rip + " << globalLabel(op) << "]\n";
            else out_ << "  mov " << r32 << ", DWORD PTR [rip + " << globalLabel(op) << "]\n";
        } else {
            if (op.type == Type::charType()) out_ << "  movsx " << r32 << ", BYTE PTR [rbp - " << offset(op) << "]\n";
            else out_ << "  mov " << r32 << ", DWORD PTR [rbp - " << offset(op) << "]\n";
        }
        if (!asType.isError() && asType == Type::boolType()) out_ << "  test " << r32 << ", " << r32 << "\n  setne al\n  movzx " << r32 << ", al\n";
    }

    void loadFloat(const Operand& op, const std::string& xmm, Type asType) {
        if (!isFloat(asType) || !op.type.isNumeric())
            throw std::runtime_error("backend: unsupported floating conversion from " + typeName(op.type) + " to " + typeName(asType));
        const bool asDouble = asType == Type::doubleType();
        const std::string mnemonic = asDouble ? "movsd" : "movss";
        if (op.kind == OperandKind::Literal) {
            if (op.type == Type::intType() || op.type == Type::charType()) {
                loadInt(op, "eax");
                out_ << (asDouble ? "  cvtsi2sd " : "  cvtsi2ss ") << xmm << ", eax\n";
                return;
            }
            if (!isFloat(op.type)) throw std::runtime_error("backend: expected floating literal");
            if (op.type == Type::floatType() && asDouble) {
                out_ << "  movss " << xmm << ", DWORD PTR [rip + " << floatLabel(op.value) << "]\n"
                     << "  cvtss2sd " << xmm << ", " << xmm << "\n";
            } else if (op.type == Type::doubleType() && !asDouble) {
                out_ << "  movsd " << xmm << ", QWORD PTR [rip + " << floatLabel(op.value) << "]\n"
                     << "  cvtsd2ss " << xmm << ", " << xmm << "\n";
            } else {
                out_ << "  " << mnemonic << " " << xmm << ", "
                     << (asDouble ? "QWORD" : "DWORD") << " PTR [rip + " << floatLabel(op.value) << "]\n";
            }
            return;
        }
        if (op.type == Type::intType() || op.type == Type::charType()) {
            loadInt(op, "eax");
            out_ << (asDouble ? "  cvtsi2sd " : "  cvtsi2ss ") << xmm << ", eax\n";
            return;
        }
        const bool sourceDouble = op.type == Type::doubleType();
        const std::string sourceWidth = sourceDouble ? "QWORD" : "DWORD";
        if (op.kind == OperandKind::Variable && op.scopeId == 0)
            out_ << "  " << (sourceDouble ? "movsd" : "movss") << " " << xmm << ", " << sourceWidth << " PTR [rip + " << globalLabel(op) << "]\n";
        else
            out_ << "  " << (sourceDouble ? "movsd" : "movss") << " " << xmm << ", " << sourceWidth << " PTR [rbp - " << offset(op) << "]\n";
        if (sourceDouble && !asDouble) out_ << "  cvtsd2ss " << xmm << ", " << xmm << "\n";
        else if (!sourceDouble && asDouble) out_ << "  cvtss2sd " << xmm << ", " << xmm << "\n";
    }

    void storeInt(const Operand& op, const std::string& reg) {
        if (!isIntLike(op.type)) throw std::runtime_error("backend: invalid integer destination type");
        if (op.kind == OperandKind::Variable && op.scopeId == 0) out_ << "  mov DWORD PTR [rip + " << globalLabel(op) << "], " << reg << "\n";
        else out_ << "  mov DWORD PTR [rbp - " << offset(op) << "], " << reg << "\n";
    }
    void storeFloat(const Operand& op, const std::string& xmm) {
        if (!isFloat(op.type)) throw std::runtime_error("backend: invalid floating destination type");
        const bool d = op.type == Type::doubleType();
        const std::string width = d ? "QWORD" : "DWORD";
        const std::string mov = d ? "movsd" : "movss";
        if (op.kind == OperandKind::Variable && op.scopeId == 0)
            out_ << "  " << mov << " " << width << " PTR [rip + " << globalLabel(op) << "], " << xmm << "\n";
        else out_ << "  " << mov << " " << width << " PTR [rbp - " << offset(op) << "], " << xmm << "\n";
    }

    void convertTo(Type target, const Operand& source, const std::string& intReg = "eax",
                   const std::string& xmm = "xmm0") {
        if (isFloat(target)) loadFloat(source, xmm, target);
        else if (isIntLike(target)) loadInt(source, intReg, target);
        else if (target == Type::stringType() && source.type == Type::stringType()) {
            if (source.kind != OperandKind::Literal && source.kind != OperandKind::Variable && source.kind != OperandKind::Temporary)
                throw std::runtime_error("backend: unsupported string operand");
            if (source.kind == OperandKind::Literal) out_ << "  lea " << reg64(intReg) << ", [rip + " << stringLabel(source.value) << "]\n";
            else if (source.kind == OperandKind::Variable && source.scopeId == 0) out_ << "  mov " << intReg << ", QWORD PTR [rip + " << globalLabel(source) << "]\n";
            else out_ << "  mov " << intReg << ", QWORD PTR [rbp - " << offset(source) << "]\n";
        } else if (target != source.type) {
            throw std::runtime_error("backend: unsupported conversion from " + typeName(source.type) + " to " + typeName(target));
        } else if (source.type == Type::stringType()) {
            if (source.kind == OperandKind::Literal) out_ << "  lea " << reg64(intReg) << ", [rip + " << stringLabel(source.value) << "]\n";
            else if (source.kind == OperandKind::Variable && source.scopeId == 0) out_ << "  mov " << intReg << ", QWORD PTR [rip + " << globalLabel(source) << "]\n";
            else out_ << "  mov " << intReg << ", QWORD PTR [rbp - " << offset(source) << "]\n";
        } else throw std::runtime_error("backend: unsupported operand type " + typeName(source.type));
    }

    void store(const Operand& dest, Type type, const Operand& src) {
        if (type.isError() || type.isVoid()) throw std::runtime_error("backend: invalid TAC assignment type");
        convertTo(type, src);
        if (isFloat(type)) storeFloat(dest, "xmm0");
        else if (type == Type::stringType()) {
            if (dest.kind == OperandKind::Variable && dest.scopeId == 0) out_ << "  mov QWORD PTR [rip + " << globalLabel(dest) << "], rax\n";
            else out_ << "  mov QWORD PTR [rbp - " << offset(dest) << "], rax\n";
        } else storeInt(dest, "eax");
    }

    void emitFunctionPrologue(const Frame& f) {
        out_ << ".text\n";
        if (f.name.empty() || f.name[0] != '.') out_ << ".globl " << functionLabel(f.name) << "\n";
        out_ << ".seh_proc " << functionLabel(f.name) << "\n" << functionLabel(f.name) << ":\n"
             << "  push rbp\n  .seh_pushreg rbp\n  mov rbp, rsp\n"
             << "  sub rsp, " << f.frameBytes << "\n  .seh_stackalloc " << f.frameBytes
             << "\n  .seh_endprologue\n";
    }
    void emitFunctionEpilogue(const Frame&, bool init = false) {
        (void)init;
        out_ << "  mov rsp, rbp\n  pop rbp\n  ret\n";
    }

    void emitFunction(const Frame& f) {
        active_ = static_cast<std::size_t>(&f - frames_.data());
        emitFunctionPrologue(f);
        std::size_t argumentIndex = 0;
        for (const auto& ins : code_.instructions) {
            if (ins.kind == TacInstructionKind::FunctionBegin && ins.function == f.name) { argumentIndex = 0; continue; }
            if (ins.kind == TacInstructionKind::FunctionEnd && ins.function == f.name) {
                out_ << "  xor eax, eax\n";
                emitFunctionEpilogue(f);
                out_ << ".seh_endproc\n";
                break;
            }
            if (ins.kind == TacInstructionKind::FunctionBegin || ins.kind == TacInstructionKind::FunctionEnd) continue;
            // Only emit instructions belonging to this function.
            if (!inFunction(f.name, ins)) continue;
            if (ins.kind == TacInstructionKind::Declare && ins.operation == "parameter") {
                if (!ins.result) throw std::runtime_error("backend: parameter declaration has no destination");
                storeIncomingParameter(*ins.result, argumentIndex++);
                continue;
            }
            emitInstruction(ins);
        }
    }

    bool inFunction(const std::string& name, const TacInstruction& target) const {
        bool active = false;
        for (const auto& ins : code_.instructions) {
            if (ins.kind == TacInstructionKind::FunctionBegin) active = ins.function == name;
            else if (ins.kind == TacInstructionKind::FunctionEnd && active) return false;
            if (&ins == &target) return active;
        }
        return false;
    }

    void storeIncomingParameter(const Operand& dest, std::size_t index) {
        static const char* xp[] = {"xmm0", "xmm1", "xmm2", "xmm3"};
        if (isFloat(dest.type)) {
            if (index < 4) storeFloat(dest, xp[index]);
            else {
                out_ << "  " << (dest.type == Type::doubleType() ? "movsd" : "movss") << " xmm4, "
                     << (dest.type == Type::doubleType() ? "QWORD" : "DWORD") << " PTR [rbp + " << 48 + (index - 4) * 8 << "]\n";
                storeFloat(dest, "xmm4");
            }
        } else if (index < 4) {
            const std::string reg32 = index == 0 ? "ecx" : index == 1 ? "edx" : index == 2 ? "r8d" : "r9d";
            if (dest.type == Type::stringType()) {
                const std::string reg64 = index == 0 ? "rcx" : index == 1 ? "rdx" : index == 2 ? "r8" : "r9";
                out_ << "  mov QWORD PTR [rbp - " << offset(dest) << "], " << reg64 << "\n";
            } else { out_ << "  mov eax, " << reg32 << "\n"; storeInt(dest, "eax"); }
        } else {
            if (dest.type == Type::stringType()) out_ << "  mov rax, QWORD PTR [rbp + " << 48 + (index - 4) * 8 << "]\n  mov QWORD PTR [rbp - " << offset(dest) << "], rax\n";
            else { out_ << "  mov eax, DWORD PTR [rbp + " << 48 + (index - 4) * 8 << "]\n"; storeInt(dest, "eax"); }
        }
    }

    void emitInstruction(const TacInstruction& ins) {
        switch (ins.kind) {
        case TacInstructionKind::FunctionBegin: case TacInstructionKind::FunctionEnd: case TacInstructionKind::Declare:
            return;
        case TacInstructionKind::Assign:
            if (!ins.result || !ins.first) throw std::runtime_error("backend: malformed Assign");
            store(*ins.result, ins.result->type, *ins.first); return;
        case TacInstructionKind::Unary:
            emitUnary(ins); return;
        case TacInstructionKind::Binary:
            emitBinary(ins); return;
        case TacInstructionKind::Label:
            if (!ins.result) throw std::runtime_error("backend: malformed Label");
            requireLabel(*ins.result);
            out_ << ins.result->value << ":\n"; return;
        case TacInstructionKind::Jump:
            if (!ins.result) throw std::runtime_error("backend: malformed Jump");
            requireLabel(*ins.result);
            out_ << "  jmp " << ins.result->value << "\n"; return;
        case TacInstructionKind::BranchFalse: case TacInstructionKind::BranchTrue:
            emitBranch(ins); return;
        case TacInstructionKind::Parameter:
            if (!ins.first) throw std::runtime_error("backend: malformed Parameter");
            pendingArguments_.push_back(*ins.first); return;
        case TacInstructionKind::Call:
            emitCall(ins); return;
        case TacInstructionKind::Return:
            emitReturn(ins); return;
        case TacInstructionKind::Read: case TacInstructionKind::Write:
            emitIo(ins); return;
        }
        throw std::runtime_error("backend: unknown TAC instruction");
    }

    void emitUnary(const TacInstruction& ins) {
        if (!ins.result || !ins.first) throw std::runtime_error("backend: malformed Unary");
        const auto& op = ins.operation;
        if (op == "!" && isFloat(ins.first->type)) {
            loadFloat(*ins.first, "xmm0", ins.first->type);
            if (ins.first->type == Type::doubleType()) out_ << "  xorpd xmm1, xmm1\n  ucomisd xmm0, xmm1\n";
            else out_ << "  xorps xmm1, xmm1\n  ucomiss xmm0, xmm1\n";
            out_ << "  sete al\n  setnp dl\n  and al, dl\n  movzx eax, al\n";
            storeInt(*ins.result, "eax");
            return;
        }
        if (isFloat(ins.result->type)) {
            loadFloat(*ins.first, "xmm0", ins.result->type);
            if (op == "-") out_ << (ins.result->type == Type::doubleType() ? "  xorpd xmm1, xmm1\n  subsd xmm1, xmm0\n  movapd xmm0, xmm1\n" : "  xorps xmm1, xmm1\n  subss xmm1, xmm0\n  movaps xmm0, xmm1\n");
            else if (op != "+") throw std::runtime_error("backend: unsupported floating unary operator '" + op + "'");
            storeFloat(*ins.result, "xmm0"); return;
        }
        loadInt(*ins.first, "eax");
        if (op == "-") out_ << "  neg eax\n";
        else if (op == "~") out_ << "  not eax\n";
        else if (op == "!") out_ << "  test eax, eax\n  sete al\n  movzx eax, al\n";
        else if (op != "+") throw std::runtime_error("backend: unsupported unary operator '" + op + "'");
        storeInt(*ins.result, "eax");
    }

    void emitComparison(const std::string& op, Type type) {
        std::string cc;
        if (op == "==") cc = "e";
        else if (op == "!=") cc = "ne";
        else if (op == "<") cc = isFloat(type) ? "b" : "l";
        else if (op == "<=") cc = isFloat(type) ? "be" : "le";
        else if (op == ">") cc = isFloat(type) ? "a" : "g";
        else if (op == ">=") cc = isFloat(type) ? "ae" : "ge";
        else throw std::runtime_error("backend: unsupported comparison '" + op + "'");
        out_ << "  set" << cc << " al\n";
        if (isFloat(type) && (op == "==" || op == "<" || op == "<=")) out_ << "  setnp dl\n  and al, dl\n";
        if (isFloat(type) && op == "!=") out_ << "  setp dl\n  or al, dl\n";
        out_ << "  movzx eax, al\n";
    }

    void emitBinary(const TacInstruction& ins) {
        if (!ins.result || !ins.first || !ins.second) throw std::runtime_error("backend: malformed Binary");
        const std::string& op = ins.operation;
        const Type calc = (op == "==" || op == "!=" || op == "<" || op == ">" || op == "<=" || op == ">=")
            ? (isFloat(ins.first->type) || isFloat(ins.second->type) ? numericPromotion(ins.first->type, ins.second->type) : Type::intType())
            : ins.result->type;
        if (isFloat(calc)) {
            loadFloat(*ins.first, "xmm0", calc); loadFloat(*ins.second, "xmm1", calc);
            const bool d = calc == Type::doubleType();
            if (op == "+") out_ << (d ? "  addsd xmm0, xmm1\n" : "  addss xmm0, xmm1\n");
            else if (op == "-") out_ << (d ? "  subsd xmm0, xmm1\n" : "  subss xmm0, xmm1\n");
            else if (op == "*") out_ << (d ? "  mulsd xmm0, xmm1\n" : "  mulss xmm0, xmm1\n");
            else if (op == "/") out_ << (d ? "  divsd xmm0, xmm1\n" : "  divss xmm0, xmm1\n");
            else if (op == "==" || op == "!=" || op == "<" || op == ">" || op == "<=" || op == ">=") {
                out_ << (d ? "  ucomisd xmm0, xmm1\n" : "  ucomiss xmm0, xmm1\n");
                emitComparison(op, calc); storeInt(*ins.result, "eax"); return;
            } else throw std::runtime_error("backend: unsupported floating binary operator '" + op + "'");
            storeFloat(*ins.result, "xmm0"); return;
        }
        loadInt(*ins.first, "eax", Type::intType()); loadInt(*ins.second, "r10d", Type::intType());
        if (op == "+") out_ << "  add eax, r10d\n";
        else if (op == "-") out_ << "  sub eax, r10d\n";
        else if (op == "*") out_ << "  imul eax, r10d\n";
        else if (op == "/" || op == "%") {
            out_ << "  cdq\n  idiv r10d\n";
            if (op == "%") out_ << "  mov eax, edx\n";
        } else if (op == "&") out_ << "  and eax, r10d\n";
        else if (op == "|") out_ << "  or eax, r10d\n";
        else if (op == "^") out_ << "  xor eax, r10d\n";
        else if (op == "==" || op == "!=" || op == "<" || op == ">" || op == "<=" || op == ">=") {
            out_ << "  cmp eax, r10d\n";
            emitComparison(op, Type::intType()); storeInt(*ins.result, "eax"); return;
        } else throw std::runtime_error("backend: unsupported integer binary operator '" + op + "'");
        storeInt(*ins.result, "eax");
    }

    void emitBranch(const TacInstruction& ins) {
        if (!ins.first || !ins.result) throw std::runtime_error("backend: malformed conditional branch");
        requireLabel(*ins.result);
        const bool branchWhenTrue = ins.kind == TacInstructionKind::BranchTrue;
        if (isFloat(ins.first->type)) {
            loadFloat(*ins.first, "xmm0", ins.first->type);
            if (ins.first->type == Type::doubleType()) out_ << "  xorpd xmm1, xmm1\n  ucomisd xmm0, xmm1\n";
            else out_ << "  xorps xmm1, xmm1\n  ucomiss xmm0, xmm1\n";
            if (branchWhenTrue) out_ << "  jp " << ins.result->value << "\n  jne " << ins.result->value << "\n";
            else {
                const auto local = ".Loptiq_not_taken_" + std::to_string(branchCounter_++);
                out_ << "  jp " << local << "\n  jne " << ins.result->value << "\n" << local << ":\n";
            }
        } else {
            loadInt(*ins.first, "eax"); out_ << "  test eax, eax\n  " << (branchWhenTrue ? "jnz " : "jz ") << ins.result->value << "\n";
        }
    }
    std::size_t branchCounter_ = 0;

    void emitCall(const TacInstruction& ins) {
        if (pendingArguments_.size() != ins.argumentCount)
            throw std::runtime_error("backend: call argument count does not match preceding PARAM instructions");
        const auto found = functionIndex_.find(ins.function);
        if (found == functionIndex_.end()) throw std::runtime_error("backend: unresolved function '" + ins.function + "'");
        if (!validAssemblerName(ins.function)) throw std::runtime_error("backend: invalid called function symbol");
        const Frame& callee = frames_[found->second];
        if (pendingArguments_.size() != callee.parameterTypes.size())
            throw std::runtime_error("backend: call to '" + ins.function + "' does not match its defined parameter count");
        for (std::size_t i = 0; i < pendingArguments_.size(); ++i) {
            const Type target = i < callee.parameterTypes.size() ? callee.parameterTypes[i] : pendingArguments_[i].type;
            const Operand& arg = pendingArguments_[i];
            if (i < 4) {
                if (isFloat(target)) {
                    loadFloat(arg, "xmm" + std::to_string(i), target);
                } else {
                    convertTo(target, arg, i == 0 ? "rcx" : i == 1 ? "rdx" : i == 2 ? "r8" : "r9");
                }
            } else {
                if (isFloat(target)) {
                    loadFloat(arg, "xmm4", target);
                    out_ << "  " << (target == Type::doubleType() ? "movq rax, xmm4\n" : "movd eax, xmm4\n") << "  mov QWORD PTR [rsp + " << 32 + (i - 4) * 8 << "], rax\n";
                } else {
                    convertTo(target, arg, "rax");
                    out_ << "  mov QWORD PTR [rsp + " << 32 + (i - 4) * 8 << "], rax\n";
                }
            }
        }
        out_ << "  call " << functionLabel(ins.function) << "\n";
        if (ins.result) {
            if (isFloat(ins.result->type)) storeFloat(*ins.result, "xmm0");
            else storeInt(*ins.result, "eax");
        }
        pendingArguments_.clear();
    }

    void emitReturn(const TacInstruction& ins) {
        if (ins.first) {
            const Type t = frame().returnType;
            convertTo(t, *ins.first);
            if (isFloat(t)) out_ << (t == Type::doubleType() ? "  movapd xmm0, xmm0\n" : "  movaps xmm0, xmm0\n");
            else out_ << "  mov eax, eax\n";
        } else if (frame().returnType == Type::voidType()) out_ << "  xor eax, eax\n";
        else out_ << "  xor eax, eax\n";
        emitFunctionEpilogue(frame());
    }

    void emitIo(const TacInstruction& ins) {
        const bool input = ins.kind == TacInstructionKind::Read;
        const Operand* value = input ? (ins.result ? &*ins.result : nullptr) : (ins.first ? &*ins.first : nullptr);
        if (!value) throw std::runtime_error("backend: malformed stream I/O instruction");
        if (input && value->type == Type::stringType())
            throw std::runtime_error("backend: string input requires a bounded buffer, which this subset does not provide");
        out_ << "  lea rcx, [rip + .Lfmt_" << (input ? "in_" : "out_") << typeName(value->type) << "]\n";
        if (input) {
            out_ << "  xor ecx, ecx\n  call fflush\n";
            out_ << "  lea rcx, [rip + .Lfmt_in_" << typeName(value->type) << "]\n";
            if (value->kind == OperandKind::Variable && value->scopeId == 0) out_ << "  lea rdx, [rip + " << globalLabel(*value) << "]\n";
            else out_ << "  lea rdx, [rbp - " << offset(*value) << "]\n";
            out_ << "  call scanf\n";
            if (value->type == Type::boolType()) {
                if (value->kind == OperandKind::Variable && value->scopeId == 0)
                    out_ << "  mov eax, DWORD PTR [rip + " << globalLabel(*value) << "]\n";
                else out_ << "  mov eax, DWORD PTR [rbp - " << offset(*value) << "]\n";
                out_ << "  test eax, eax\n  setne al\n  movzx eax, al\n";
                storeInt(*value, "eax");
            }
            return;
        } else if (value->type == Type::stringType()) {
            convertTo(Type::stringType(), *value, "rdx");
        } else if (isFloat(value->type)) {
            loadFloat(*value, "xmm1", value->type);
            if (value->type == Type::floatType()) out_ << "  cvtss2sd xmm1, xmm1\n";
            out_ << "  movq rdx, xmm1\n";
        } else {
            convertTo(Type::intType(), *value, "rdx");
        }
        out_ << "  call printf\n";
    }

    void emitFormatStrings() {
        out_ << ".section .rdata,\"dr\"\n";
        const Type types[] = {Type::intType(), Type::floatType(), Type::doubleType(), Type::charType(), Type::boolType(), Type::stringType()};
        for (Type type : types) {
            const std::string name = typeName(type);
            out_ << ".Lfmt_out_" << name << ":\n  .asciz \"" << scalarFormat(type, false) << "\"\n";
            out_ << ".Lfmt_in_" << name << ":\n  .asciz \"" << scalarFormat(type, true) << "\"\n";
        }
    }
};

} // namespace

std::string emitWindowsX64Assembly(const TacProgram& program, const BackendOptions& options) {
    Emitter emitter(program);
    return emitter.run(options);
}

} // namespace optiq::cpp

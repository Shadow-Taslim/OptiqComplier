#include "optiq/cpp/optimizer.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace optiq::cpp {
namespace {

using Facts = std::unordered_map<std::string, Operand>;
using Names = std::unordered_set<std::string>;

std::string identity(const Operand& operand) {
    if (operand.kind == OperandKind::Variable)
        return "v:" + std::to_string(operand.scopeId) + ":" + operand.value;
    if (operand.kind == OperandKind::Temporary) return "t:" + operand.value;
    return {};
}

bool isValue(const Operand& operand) {
    return operand.kind == OperandKind::Variable || operand.kind == OperandKind::Temporary;
}

Operand resolve(Operand value, const Facts& facts) {
    Names seen;
    while (isValue(value)) {
        const auto key = identity(value);
        if (!seen.insert(key).second) break;
        const auto found = facts.find(key);
        if (found == facts.end()) break;
        value = found->second;
    }
    return value;
}

void replaceUses(TacInstruction& instruction, const Facts& facts) {
    auto update = [&](std::optional<Operand>& operand) {
        if (operand && isValue(*operand)) operand = resolve(*operand, facts);
    };
    switch (instruction.kind) {
    case TacInstructionKind::Assign:
    case TacInstructionKind::Unary:
    case TacInstructionKind::Return:
    case TacInstructionKind::Parameter:
    case TacInstructionKind::Write:
    case TacInstructionKind::BranchFalse:
    case TacInstructionKind::BranchTrue:
        update(instruction.first);
        break;
    case TacInstructionKind::Binary:
        update(instruction.first);
        update(instruction.second);
        break;
    default:
        break;
    }
}

std::optional<std::int64_t> integerValue(const Operand& operand) {
    if (operand.kind != OperandKind::Literal ||
        (operand.type != Type::intType() && operand.type != Type::charType())) return std::nullopt;
    std::int64_t value = 0;
    const auto result = std::from_chars(operand.value.data(),
        operand.value.data() + operand.value.size(), value);
    if (result.ec != std::errc{} || result.ptr != operand.value.data() + operand.value.size())
        return std::nullopt;
    return value;
}

std::optional<double> floatingValue(const Operand& operand) {
    if (operand.kind != OperandKind::Literal ||
        (operand.type != Type::floatType() && operand.type != Type::doubleType())) return std::nullopt;
    std::string text = operand.value;
    if (!text.empty() && (text.back() == 'f' || text.back() == 'F')) text.pop_back();
    char* end = nullptr;
    const double result = operand.type == Type::floatType()
        ? static_cast<double>(std::strtof(text.c_str(), &end))
        : std::strtod(text.c_str(), &end);
    if (end != text.c_str() + text.size() || !std::isfinite(result)) return std::nullopt;
    return result;
}

std::optional<std::string> formatFloating(double value, Type type) {
    if (type == Type::floatType()) {
        const float rounded = static_cast<float>(value);
        if (!std::isfinite(rounded)) return std::nullopt;
        char buffer[64];
        const auto formatted = std::to_chars(buffer, buffer + sizeof(buffer), rounded,
            std::chars_format::general, std::numeric_limits<float>::max_digits10);
        if (formatted.ec != std::errc{}) return std::nullopt;
        return std::string(buffer, formatted.ptr) + "f";
    }
    if (!std::isfinite(value)) return std::nullopt;
    char buffer[128];
    const auto formatted = std::to_chars(buffer, buffer + sizeof(buffer), value,
        std::chars_format::general, std::numeric_limits<double>::max_digits10);
    if (formatted.ec != std::errc{}) return std::nullopt;
    return std::string(buffer, formatted.ptr);
}

std::optional<bool> booleanValue(const Operand& operand) {
    if (operand.kind != OperandKind::Literal) return std::nullopt;
    if (operand.type == Type::boolType()) {
        if (operand.value == "true") return true;
        if (operand.value == "false") return false;
    }
    if (auto integer = integerValue(operand)) return *integer != 0;
    if (auto floating = floatingValue(operand)) return *floating != 0.0;
    return std::nullopt;
}

Operand literal(std::string text, Type type) {
    return Operand{OperandKind::Literal, std::move(text), 0, type};
}

bool checkedAdd(std::int64_t a, std::int64_t b, std::int64_t& result) {
    if ((b > 0 && a > std::numeric_limits<std::int64_t>::max() - b) ||
        (b < 0 && a < std::numeric_limits<std::int64_t>::min() - b)) return false;
    result = a + b;
    return true;
}

bool checkedSubtract(std::int64_t a, std::int64_t b, std::int64_t& result) {
    if ((b < 0 && a > std::numeric_limits<std::int64_t>::max() + b) ||
        (b > 0 && a < std::numeric_limits<std::int64_t>::min() + b)) return false;
    result = a - b;
    return true;
}

bool checkedMultiply(std::int64_t a, std::int64_t b, std::int64_t& result) {
    if (a == 0 || b == 0) { result = 0; return true; }
    if ((a == -1 && b == std::numeric_limits<std::int64_t>::min()) ||
        (b == -1 && a == std::numeric_limits<std::int64_t>::min())) return false;
    if (a > 0) {
        if ((b > 0 && a > std::numeric_limits<std::int64_t>::max() / b) ||
            (b < 0 && b < std::numeric_limits<std::int64_t>::min() / a)) return false;
    } else {
        if ((b > 0 && a < std::numeric_limits<std::int64_t>::min() / b) ||
            (b < 0 && a < std::numeric_limits<std::int64_t>::max() / b)) return false;
    }
    result = a * b;
    return true;
}

std::optional<Operand> foldUnary(const TacInstruction& instruction) {
    if (!instruction.first || instruction.first->kind != OperandKind::Literal) return std::nullopt;
    const Operand& value = *instruction.first;
    if (instruction.operation == "!") {
        if (auto boolean = booleanValue(value)) return literal(*boolean ? "false" : "true", Type::boolType());
        return std::nullopt;
    }
    if (auto integer = integerValue(value)) {
        if (instruction.operation == "+") return literal(std::to_string(*integer), instruction.result->type);
        if (instruction.operation == "-" && *integer != std::numeric_limits<std::int64_t>::min())
            return literal(std::to_string(-*integer), instruction.result->type);
        if (instruction.operation == "~") return literal(std::to_string(~*integer), instruction.result->type);
    }
    if (auto number = floatingValue(value)) {
        if (instruction.operation == "+") return literal(value.value, instruction.result->type);
        if (instruction.operation == "-") {
            if (auto text = formatFloating(-*number, instruction.result->type))
                return literal(*text, instruction.result->type);
        }
    }
    return std::nullopt;
}

std::optional<Operand> foldBinary(const TacInstruction& instruction) {
    if (!instruction.first || !instruction.second || !instruction.result) return std::nullopt;
    const auto& left = *instruction.first;
    const auto& right = *instruction.second;
    const auto& op = instruction.operation;

    if (left.type == Type::boolType() && right.type == Type::boolType() &&
        (op == "==" || op == "!=")) {
        auto a = booleanValue(left), b = booleanValue(right);
        if (!a || !b) return std::nullopt;
        const bool equal = *a == *b;
        return literal((op == "==" ? equal : !equal) ? "true" : "false", Type::boolType());
    }

    const auto li = integerValue(left), ri = integerValue(right);
    if (li && ri) {
        std::int64_t value = 0;
        bool safe = true;
        if (op == "+") safe = checkedAdd(*li, *ri, value);
        else if (op == "-") safe = checkedSubtract(*li, *ri, value);
        else if (op == "*") safe = checkedMultiply(*li, *ri, value);
        else if (op == "/") {
            if (*ri == 0 || (*li == std::numeric_limits<std::int64_t>::min() && *ri == -1)) safe = false;
            else value = *li / *ri;
        } else if (op == "%") {
            if (*ri == 0 || (*li == std::numeric_limits<std::int64_t>::min() && *ri == -1)) safe = false;
            else value = *li % *ri;
        } else if (op == "&") value = *li & *ri;
        else if (op == "|") value = *li | *ri;
        else if (op == "^") value = *li ^ *ri;
        else if (op == "==") return literal(*li == *ri ? "true" : "false", Type::boolType());
        else if (op == "!=") return literal(*li != *ri ? "true" : "false", Type::boolType());
        else if (op == "<") return literal(*li < *ri ? "true" : "false", Type::boolType());
        else if (op == ">") return literal(*li > *ri ? "true" : "false", Type::boolType());
        else if (op == "<=") return literal(*li <= *ri ? "true" : "false", Type::boolType());
        else if (op == ">=") return literal(*li >= *ri ? "true" : "false", Type::boolType());
        else return std::nullopt;
        if (!safe) return std::nullopt;
        return literal(std::to_string(value), instruction.result->type);
    }

    const auto lf = floatingValue(left), rf = floatingValue(right);
    if (!lf || !rf) return std::nullopt;
    if (op == "==") return literal(*lf == *rf ? "true" : "false", Type::boolType());
    if (op == "!=") return literal(*lf != *rf ? "true" : "false", Type::boolType());
    if (op == "<") return literal(*lf < *rf ? "true" : "false", Type::boolType());
    if (op == ">") return literal(*lf > *rf ? "true" : "false", Type::boolType());
    if (op == "<=") return literal(*lf <= *rf ? "true" : "false", Type::boolType());
    if (op == ">=") return literal(*lf >= *rf ? "true" : "false", Type::boolType());
    double result = 0.0;
    if (instruction.result->type == Type::floatType()) {
        const float a = static_cast<float>(*lf), b = static_cast<float>(*rf);
        float rounded = 0.0f;
        if (op == "+") rounded = a + b;
        else if (op == "-") rounded = a - b;
        else if (op == "*") rounded = a * b;
        else if (op == "/") { if (b == 0.0f) return std::nullopt; rounded = a / b; }
        else return std::nullopt;
        result = rounded;
    } else {
        if (op == "+") result = *lf + *rf;
        else if (op == "-") result = *lf - *rf;
        else if (op == "*") result = *lf * *rf;
        else if (op == "/") { if (*rf == 0.0) return std::nullopt; result = *lf / *rf; }
        else return std::nullopt;
    }
    if (auto text = formatFloating(result, instruction.result->type))
        return literal(*text, instruction.result->type);
    return std::nullopt;
}

bool isZero(const Operand& operand) {
    if (auto value = integerValue(operand)) return *value == 0;
    if (auto value = floatingValue(operand)) return *value == 0.0;
    return operand.type == Type::boolType() && operand.value == "false";
}
bool isOne(const Operand& operand) {
    if (auto value = integerValue(operand)) return *value == 1;
    if (auto value = floatingValue(operand)) return *value == 1.0;
    return false;
}

std::optional<Operand> simplifyBinary(const TacInstruction& instruction) {
    if (!instruction.first || !instruction.second || !instruction.result) return std::nullopt;
    const auto& a = *instruction.first;
    const auto& b = *instruction.second;
    const auto& op = instruction.operation;
    const bool integral = instruction.result->type == Type::intType() &&
        a.type == Type::intType() && b.type == Type::intType();
    if (!integral) return std::nullopt;
    if ((op == "+" && isZero(b)) || (op == "-" && isZero(b)) ||
        (op == "*" && isOne(b)) || (op == "/" && isOne(b))) return a;
    if ((op == "+" && isZero(a)) || (op == "*" && isOne(a))) return b;
    if (integral && op == "*" && (isZero(a) || isZero(b)))
        return literal("0", instruction.result->type);
    return std::nullopt;
}

std::optional<Operand> definition(const TacInstruction& instruction) {
    switch (instruction.kind) {
    case TacInstructionKind::Declare:
    case TacInstructionKind::Assign:
    case TacInstructionKind::Unary:
    case TacInstructionKind::Binary:
    case TacInstructionKind::Call:
    case TacInstructionKind::Read:
        return instruction.result;
    default:
        return std::nullopt;
    }
}

void killFacts(Facts& facts, const Operand& destination) {
    const auto killed = identity(destination);
    if (killed.empty()) return;
    Names invalid{killed};
    bool changed = true;
    while (changed) {
        changed = false;
        for (const auto& [key, value] : facts) {
            if (isValue(value) && invalid.count(identity(value)) && invalid.insert(key).second)
                changed = true;
        }
    }
    for (const auto& key : invalid) facts.erase(key);
}

void recordFact(Facts& facts, const TacInstruction& instruction) {
    const auto dest = definition(instruction);
    if (!dest || !isValue(*dest)) return;
    killFacts(facts, *dest);
    if (instruction.kind != TacInstructionKind::Assign || !instruction.first ||
        dest->type != instruction.first->type) return;
    const Operand source = *instruction.first;
    if (source.kind == OperandKind::Literal || isValue(source)) facts[identity(*dest)] = source;
}

bool truthOf(const Operand& operand, bool& truth) {
    if (auto value = booleanValue(operand)) { truth = *value; return true; }
    return false;
}

void optimizeBlock(TacProgram& output, const TacProgram& input,
                   std::size_t first, std::size_t last) {
    Facts facts;
    for (std::size_t index = first; index < last; ++index) {
        TacInstruction instruction = input.instructions[index];
        replaceUses(instruction, facts);
        bool emitInstruction = true;

        if (instruction.kind == TacInstructionKind::Unary && instruction.result) {
            if (auto folded = foldUnary(instruction)) {
                instruction.kind = TacInstructionKind::Assign;
                instruction.first = *folded;
                instruction.second.reset();
                instruction.operation.clear();
            }
        } else if (instruction.kind == TacInstructionKind::Binary && instruction.result) {
            if (auto folded = foldBinary(instruction)) {
                instruction.kind = TacInstructionKind::Assign;
                instruction.first = *folded;
                instruction.second.reset();
                instruction.operation.clear();
            } else if (auto simplified = simplifyBinary(instruction)) {
                instruction.kind = TacInstructionKind::Assign;
                instruction.first = *simplified;
                instruction.second.reset();
                instruction.operation.clear();
            }
        } else if ((instruction.kind == TacInstructionKind::BranchFalse ||
                    instruction.kind == TacInstructionKind::BranchTrue) && instruction.first &&
                   instruction.result) {
            bool condition = false;
            if (truthOf(*instruction.first, condition)) {
                const bool taken = instruction.kind == TacInstructionKind::BranchTrue
                    ? condition : !condition;
                if (taken) {
                    instruction.kind = TacInstructionKind::Jump;
                    instruction.first.reset();
                } else {
                    // A never-taken branch has no effect.
                    emitInstruction = false;
                }
            }
        }

        if (!emitInstruction) continue;
        recordFact(facts, instruction);
        output.instructions.push_back(std::move(instruction));

        // Calls and I/O can observe or change state outside this block's facts.
        const auto kind = output.instructions.back().kind;
        if (kind == TacInstructionKind::Call || kind == TacInstructionKind::Read ||
            kind == TacInstructionKind::Write) facts.clear();
    }
}

struct Block {
    std::size_t first = 0;
    std::size_t last = 0;
    std::size_t region = 0;
    std::vector<std::size_t> successors;
};

bool isTerminator(TacInstructionKind kind) {
    return kind == TacInstructionKind::Jump || kind == TacInstructionKind::BranchFalse ||
           kind == TacInstructionKind::BranchTrue || kind == TacInstructionKind::Return ||
           kind == TacInstructionKind::FunctionEnd;
}

std::vector<Block> makeBlocks(const TacProgram& program) {
    const auto size = program.instructions.size();
    if (!size) return {};
    std::unordered_set<std::size_t> starts{0};
    for (std::size_t i = 0; i < size; ++i) {
        const auto kind = program.instructions[i].kind;
        if (kind == TacInstructionKind::Label || kind == TacInstructionKind::FunctionBegin ||
            kind == TacInstructionKind::FunctionEnd) starts.insert(i);
        if (isTerminator(kind) || kind == TacInstructionKind::Call ||
            kind == TacInstructionKind::Read || kind == TacInstructionKind::Write) {
            if (i + 1 < size) starts.insert(i + 1);
        }
    }
    std::vector<std::size_t> indexes(starts.begin(), starts.end());
    std::sort(indexes.begin(), indexes.end());
    std::vector<Block> blocks;
    std::size_t region = 0, nextRegion = 1;
    for (std::size_t k = 0; k < indexes.size(); ++k) {
        const auto first = indexes[k];
        if (program.instructions[first].kind == TacInstructionKind::FunctionBegin) region = nextRegion++;
        const auto last = k + 1 < indexes.size() ? indexes[k + 1] : size;
        blocks.push_back(Block{first, last, region, {}});
        if (program.instructions[last - 1].kind == TacInstructionKind::FunctionEnd) region = 0;
    }
    return blocks;
}

bool connectBlocks(const TacProgram& program, std::vector<Block>& blocks) {
    std::unordered_map<std::string, std::size_t> labels;
    for (std::size_t b = 0; b < blocks.size(); ++b) {
        for (std::size_t i = blocks[b].first; i < blocks[b].last; ++i) {
            const auto& instruction = program.instructions[i];
            if (instruction.kind != TacInstructionKind::Label) continue;
            if (!instruction.result || !labels.emplace(instruction.result->value, b).second) return false;
        }
    }
    auto addTarget = [&](Block& block, const TacInstruction& instruction) {
        if (!instruction.result || instruction.result->kind != OperandKind::Label) return false;
        const auto found = labels.find(instruction.result->value);
        if (found == labels.end() || blocks[found->second].region != block.region) return false;
        block.successors.push_back(found->second);
        return true;
    };
    for (std::size_t b = 0; b < blocks.size(); ++b) {
        auto& block = blocks[b];
        const auto& terminal = program.instructions[block.last - 1];
        bool fallthrough = true;
        if (terminal.kind == TacInstructionKind::Jump) {
            if (!addTarget(block, terminal)) return false;
            fallthrough = false;
        } else if (terminal.kind == TacInstructionKind::BranchFalse ||
                   terminal.kind == TacInstructionKind::BranchTrue) {
            if (!addTarget(block, terminal)) return false;
        } else if (terminal.kind == TacInstructionKind::Return ||
                   terminal.kind == TacInstructionKind::FunctionEnd) {
            fallthrough = false;
        }
        if (fallthrough && b + 1 < blocks.size() && blocks[b + 1].region == block.region)
            block.successors.push_back(b + 1);
    }
    return true;
}

std::vector<bool> reachableBlocks(const TacProgram& program, const std::vector<Block>& blocks,
                                  bool cfgValid) {
    std::vector<bool> reachable(blocks.size(), false);
    if (blocks.empty()) return reachable;
    if (!cfgValid) { std::fill(reachable.begin(), reachable.end(), true); return reachable; }
    std::vector<std::size_t> work;
    bool hasGlobal = false;
    for (std::size_t b = 0; b < blocks.size(); ++b) {
        const auto& first = program.instructions[blocks[b].first];
        if (first.kind == TacInstructionKind::FunctionBegin ||
            first.kind == TacInstructionKind::FunctionEnd) work.push_back(b);
        if (blocks[b].region == 0 && !hasGlobal) { work.push_back(b); hasGlobal = true; }
    }
    while (!work.empty()) {
        const auto current = work.back(); work.pop_back();
        if (reachable[current]) continue;
        reachable[current] = true;
        for (const auto next : blocks[current].successors) work.push_back(next);
    }
    return reachable;
}

void addUse(Names& names, const std::optional<Operand>& operand) {
    if (operand && isValue(*operand)) names.insert(identity(*operand));
}
void addUses(Names& names, const TacInstruction& instruction) {
    switch (instruction.kind) {
    case TacInstructionKind::Assign: case TacInstructionKind::Unary:
    case TacInstructionKind::Return: case TacInstructionKind::Parameter:
    case TacInstructionKind::Write: case TacInstructionKind::BranchFalse:
    case TacInstructionKind::BranchTrue: addUse(names, instruction.first); break;
    case TacInstructionKind::Binary: addUse(names, instruction.first); addUse(names, instruction.second); break;
    default: break;
    }
}

void addDef(Names& names, const TacInstruction& instruction) {
    const auto dest = definition(instruction);
    if (dest && isValue(*dest)) names.insert(identity(*dest));
}

void eliminateDeadCode(TacProgram& program, const std::vector<Block>& blocks,
                       const std::vector<bool>& reachable) {
    const auto count = blocks.size();
    std::vector<Names> use(count), def(count), liveIn(count), liveOut(count);
    for (std::size_t b = 0; b < count; ++b) {
        if (!reachable[b]) continue;
        for (std::size_t i = blocks[b].first; i < blocks[b].last; ++i) {
            Names instructionUses;
            addUses(instructionUses, program.instructions[i]);
            for (const auto& name : instructionUses) if (!def[b].count(name)) use[b].insert(name);
            addDef(def[b], program.instructions[i]);
        }
    }
    bool changed = true;
    while (changed) {
        changed = false;
        for (std::size_t reverse = count; reverse > 0; --reverse) {
            const std::size_t b = reverse - 1;
            if (!reachable[b]) continue;
            Names out;
            for (auto successor : blocks[b].successors)
                if (reachable[successor]) out.insert(liveIn[successor].begin(), liveIn[successor].end());
            Names in = use[b];
            for (const auto& name : out) if (!def[b].count(name)) in.insert(name);
            if (in != liveIn[b] || out != liveOut[b]) {
                liveIn[b] = std::move(in); liveOut[b] = std::move(out); changed = true;
            }
        }
    }

    std::vector<bool> keep(program.instructions.size(), true);
    for (std::size_t b = 0; b < count; ++b) {
        if (!reachable[b]) continue;
        Names live = liveOut[b];
        for (std::size_t index = blocks[b].last; index > blocks[b].first; --index) {
            const auto i = index - 1;
            const auto& instruction = program.instructions[i];
            const auto dest = definition(instruction);
            const bool pure = instruction.kind == TacInstructionKind::Assign ||
                instruction.kind == TacInstructionKind::Unary || instruction.kind == TacInstructionKind::Binary;
            const bool observableGlobalWrite = dest && dest->kind == OperandKind::Variable && dest->scopeId == 0;
            const bool dead = pure && dest && isValue(*dest) && !live.count(identity(*dest)) &&
                              !observableGlobalWrite;
            if (dead) { keep[i] = false; continue; }
            if (dest && isValue(*dest)) live.erase(identity(*dest));
            addUses(live, instruction);
        }
    }
    TacProgram compact;
    compact.instructions.reserve(program.instructions.size());
    for (std::size_t i = 0; i < program.instructions.size(); ++i)
        if (keep[i]) compact.instructions.push_back(std::move(program.instructions[i]));
    program = std::move(compact);
}

TacProgram optimize(const TacProgram& input) {
    // First create leaders and optimize only straight-line regions.
    const auto initialBlocks = makeBlocks(input);
    TacProgram local;
    local.instructions.reserve(input.instructions.size());
    for (const auto& block : initialBlocks) optimizeBlock(local, input, block.first, block.last);

    // Rebuild the CFG because constant propagation may have resolved branches.
    auto blocks = makeBlocks(local);
    const bool cfgValid = connectBlocks(local, blocks);
    if (!cfgValid) return local;
    const auto reachable = reachableBlocks(local, blocks, cfgValid);
    TacProgram compact;
    for (std::size_t b = 0; b < blocks.size(); ++b) {
        if (reachable[b])
            for (std::size_t i = blocks[b].first; i < blocks[b].last; ++i)
                compact.instructions.push_back(local.instructions[i]);
    }
    blocks = makeBlocks(compact);
    const bool compactCfgValid = connectBlocks(compact, blocks);
    if (!compactCfgValid) return compact;
    const auto compactReachable = reachableBlocks(compact, blocks, compactCfgValid);
    eliminateDeadCode(compact, blocks, compactReachable);
    return compact;
}

} // namespace

TacProgram optimizeTac(const TacProgram& input) { return optimize(input); }

} // namespace optiq::cpp

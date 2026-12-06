#include <cstdlib>
#include <iostream>
#include <string>

#include "optiq/cpp/parser.hpp"
#include "optiq/cpp/semantic.hpp"
#include "optiq/cpp/tac.hpp"

int main() {
    const std::string source = R"(
int twice(int x) { return x * 2; }
int main() {
  int total = 0;
  int i = 0;
  if (i == 0) { total = twice(1 + 2); } else { total = -1; }
  while (i < 4) { i++; if (i == 2) continue; if (i == 3) break; }
  for (int j = 0; j < 2; j++) { total += j; }
  do { total--; } while (total > 0);
  return total;
}
)";
    auto parsed = optiq::cpp::parse(source, "tac-test.cpp");
    if (!parsed.success()) { std::cerr << "parse failed\n"; return EXIT_FAILURE; }
    optiq::cpp::SemanticAnalyzer semantic;
    if (!semantic.analyze(*parsed.program, "tac-test.cpp")) { std::cerr << "semantic failed\n"; return EXIT_FAILURE; }
    const auto code = optiq::cpp::tacToString(optiq::cpp::generateTac(*parsed.program, semantic.symbolTable()));
    const std::string required[] = {"function twice begin", "declare int total@", "param t", "call twice, 1", "ifFalse", "goto L", "return total@"};
    for (const auto& item : required) if (code.find(item) == std::string::npos) {
        std::cerr << "missing TAC fragment: " << item << "\n" << code;
        return EXIT_FAILURE;
    }
    std::cout << "TAC generation test passed\n";
}

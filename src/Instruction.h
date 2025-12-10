#pragma once
#include <string>

struct Instruction {
    std::string op;   // opcode, e.g. "PUSHI"
    int operand = -1; // -1 means no operand
};

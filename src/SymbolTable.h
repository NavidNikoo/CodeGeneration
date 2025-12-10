// SymbolTable.h
#pragma once
#include <string>
#include <vector>
#include <iostream>

// Types allowed in A3
enum class VarType {
    Integer,
    Boolean
};

inline const char* prettyVarType(VarType t) {
    switch (t) {
        case VarType::Integer: return "integer";
        case VarType::Boolean: return "boolean";
    }
    return "unknown";
}

// One symbol table entry
struct SymbolEntry {
    std::string name;   // identifier lexeme
    VarType     type;   // integer / boolean
    int         addr;   // memory location (10000, 10001, ...)
};

class SymbolTable {
public:
    SymbolTable()
        : nextAddr_(10000) {}   // assignment requires starting at 10000

    // true if identifier already exists
    bool find(const std::string& name) const {
        for (const auto& e : table_) {
            if (e.name == name) return true;
        }
        return false;
    }

    // insert a new identifier with type; assumes caller already checked duplicates
    void insert(const std::string& name, VarType type) {
        SymbolEntry e{ name, type, nextAddr_++ };
        table_.push_back(e);
    }

    // get memory address for an identifier (used by Parser)
    int getAddress(const std::string& name) const {
        for (const auto& e : table_) {
            if (e.name == name) return e.addr;
        }
        return -1;  // shouldn't happen if parser checks correctly
    }

    // optional: get type if you want type checking
    VarType getType(const std::string& name) const {
        for (const auto& e : table_) {
            if (e.name == name) return e.type;
        }
        return VarType::Integer;
    }

    // print the table in the format prof wants
    void print(std::ostream& os) const {
        os << "Identifier  MemoryLocation  Type\n";
        for (const auto& e : table_) {
            os << e.name << "  "
               << e.addr << "  "
               << prettyVarType(e.type) << "\n";
        }
    }

private:
    std::vector<SymbolEntry> table_;
    int nextAddr_;  // next free memory location
};

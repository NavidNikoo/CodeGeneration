// Parser.cpp
#include "Parser.h"
#include <iostream>
#include <stdexcept>

// ------------ pretty token name ------------
const char* prettyTokenKind(TokenType t) {
    switch (t) {
        case TokenType::Identifier: return "Identifier";
        case TokenType::Keyword:    return "Keyword";
        case TokenType::Integer:    return "Integer";
        case TokenType::Real:       return "Real";
        case TokenType::Operator:   return "Operator";
        case TokenType::Separator:  return "Separator";
        case TokenType::String:     return "String";
        case TokenType::Unknown:    return "Unknown";
        case TokenType::EndOfFile:  return "EOF";
    }
    return "Unknown";
}

void ConsoleSink::emit(std::string_view line) {
    std::cout << line << "\n";
}

struct ParseError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// ------------ small utils ------------
static inline bool contains(std::string_view s, std::string_view sub) {
    return s.find(sub) != std::string_view::npos;
}

// ------------ Parser impl ------------
Parser::Parser(Lexer& lex, TraceConfig trace, ParserPolicy policy,
               std::shared_ptr<ProductionSink> sink)
    : lex_(lex),
      trace_(std::move(trace)),
      policy_(std::move(policy)),
      sink_(std::move(sink)) {
    advance();
}

void Parser::parse(StartSymbol start) {
    switch (start) {
        case StartSymbol::Program:    parseRat25F();    break;
        case StartSymbol::Statement:  parseStatement(); break;
        case StartSymbol::Expression: parseExpression(); break;
    }
}

void Parser::advance() { tok_ = lex_.nextToken(); }

bool Parser::isKw(const char* s) const {
    if (!policy_.lenientKeywords) {
        return (tok_.type == TokenType::Keyword) && (tok_.lexeme == s);
    }
    if (tok_.type == TokenType::Keyword || tok_.type == TokenType::Identifier)
        return tok_.lexeme == s;
    return false;
}
bool Parser::isOp(const char* s) const {
    return tok_.type == TokenType::Operator && tok_.lexeme == s;
}
bool Parser::isSep(const char* s) const {
    return tok_.type == TokenType::Separator && tok_.lexeme == s;
}

[[noreturn]] void Parser::errorHere(const std::string& msg) const {
    throw ParseError("Syntax error: " + msg +
                     " at line " + std::to_string(tok_.line) +
                     ", col " + std::to_string(tok_.col) +
                     " (near '" + tok_.lexeme + "')");
}

void Parser::echoToken() {
    if (!policy_.echoTokens) return;
    if (tok_.type == TokenType::EndOfFile) return;
    std::cout << "Token: " << prettyTokenKind(tok_.type)
              << " Lexeme: " << tok_.lexeme << "\n";
}

void Parser::prod(Rule r, const char* text) {
    if (!trace_.master) return;

    if (!trace_.enabled.empty() && trace_.enabled.count(r) == 0)
        return;

    if (trace_.hideEpsilon && contains(text, "ε")) return;
    if (trace_.hideOpt && contains(text, "Opt ")) return;
    if (trace_.hideScaffolding &&
        (contains(text, "Rat25F") || contains(text, "Statement List"))) return;

    sink_->emit(text);
}

// ------------ expect / consume ------------
void Parser::expectIdentifier() {
    if (tok_.type != TokenType::Identifier) errorHere("identifier expected");
    echoToken();
    advance();
}

void Parser::expectKw(const char* s) {
    if (!isKw(s)) errorHere(std::string("'") + s + "' expected");
    echoToken();
    advance();
}

void Parser::expectOp(const char* s) {
    if (!isOp(s)) errorHere(std::string("operator '") + s + "' expected");
    echoToken();
    advance();
}

void Parser::expectSep(const char* s) {
    if (!isSep(s)) errorHere(std::string("separator '") + s + "' expected");
    echoToken();
    advance();
}

std::string Parser::consumeIdentifier() {
    if (tok_.type != TokenType::Identifier) {
        errorHere("identifier expected");
    }
    std::string name = tok_.lexeme;
    echoToken();
    advance();
    return name;
}

// =================== Grammar ===================

// <Rat25F> -> <Opt Function Definitions> <Opt Declaration List> <Statement List>
void Parser::parseRat25F() {
    prod(Rule::Rat25F,
         "<Rat25F> -> <Opt Function Definitions> <Opt Declaration List> <Statement List>");
    skipBannerStrings();
    parseOptFunctionDefinitions();   // will be ε for A3
    skipBannerStrings();
    parseOptDeclarationList();
    skipBannerStrings();
    parseStatementList();
}

// ----- Function defs (kept but not used in A3) -----
void Parser::parseOptFunctionDefinitions() {
    skipBannerStrings();
    if (isKw("function")) {
        prod(Rule::OptFuncDefs,
             "<Opt Function Definitions> -> <Function Definitions>");
        parseFunctionDefinitions();
    } else {
        prod(Rule::OptFuncDefs, "<Opt Function Definitions> -> ε");
    }
}

void Parser::parseFunctionDefinitions() {
    prod(Rule::FuncDefs,
         "<Function Definitions> -> <Function> <Function Definitions Prime>");
    parseFunction();
    parseFunctionDefinitionsPrime();
}

void Parser::parseFunctionDefinitionsPrime() {
    skipBannerStrings();
    if (isKw("function")) {
        prod(Rule::FuncDefsPrime,
             "<Function Definitions Prime> -> <Function> <Function Definitions Prime>");
        parseFunction();
        parseFunctionDefinitionsPrime();
    } else {
        prod(Rule::FuncDefsPrime, "<Function Definitions Prime> -> ε");
    }
}

void Parser::parseFunction() {
    prod(Rule::Function,
         "<Function> -> function <Identifier> ( <Opt Parameter List> ) "
         "<Opt Declaration List> <Body>");
    expectKw("function");

    std::string fname = consumeIdentifier();
    if (symtab_.find(fname)) {
        errorHere("identifier '" + fname + "' already declared");
    } else {
        symtab_.insert(fname, VarType::Integer);
    }

    expectSep("(");
    parseOptParameterList();
    expectSep(")");
    parseOptDeclarationList();
    parseBody();
}

void Parser::parseOptParameterList() {
    if (tok_.type == TokenType::Identifier) {
        prod(Rule::OptParamList, "<Opt Parameter List> -> <Parameter List>");
        parseParameterList();
    } else {
        prod(Rule::OptParamList, "<Opt Parameter List> -> ε");
    }
}

void Parser::parseParameterList() {
    prod(Rule::ParamList,
         "<Parameter List> -> <Parameter> <Parameter List Prime>");
    parseParameter();
    parseParameterListPrime();
}

void Parser::parseParameterListPrime() {
    if (isSep(",")) {
        prod(Rule::ParamListPrime,
             "<Parameter List Prime> -> , <Parameter> <Parameter List Prime>");
        expectSep(",");
        parseParameter();
        parseParameterListPrime();
    } else {
        prod(Rule::ParamListPrime, "<Parameter List Prime> -> ε");
    }
}

void Parser::parseParameter() {
    prod(Rule::Parameter, "<Parameter> -> <IDs> <Qualifier>");

    std::string name = consumeIdentifier();
    VarType t = parseQualifier();
    if (!symtab_.find(name)) {
        symtab_.insert(name, t);
    } else {
        errorHere("parameter '" + name + "' already declared");
    }
}

// For Assignment 3: no real type is allowed.
VarType Parser::parseQualifier() {
    if (isKw("integer")) {
        prod(Rule::Qualifier, "<Qualifier> -> integer");
        echoToken();
        advance();
        return VarType::Integer;
    } else if (isKw("boolean")) {
        prod(Rule::Qualifier, "<Qualifier> -> boolean");
        echoToken();
        advance();
        return VarType::Boolean;
    } else if (isKw("real")) {
        errorHere("real type is not allowed in this assignment");
    } else {
        errorHere("qualifier (integer|boolean) expected");
    }
}

void Parser::parseBody() {
    prod(Rule::Body, "<Body> -> { <Opt Statement List> }");
    expectSep("{");
    parseOptStatementList();
    expectSep("}");
}

// ----- Declarations -----
void Parser::parseOptDeclarationList() {
    if (isKw("integer") || isKw("boolean") || isKw("real")) {
        prod(Rule::OptDeclList,
             "<Opt Declaration List> -> <Declaration List>");
        parseDeclarationList();
    } else {
        prod(Rule::OptDeclList, "<Opt Declaration List> -> ε");
    }
}

void Parser::parseDeclarationList() {
    prod(Rule::DeclList,
         "<Declaration List> -> <Declaration> ; <Declaration List Prime>");
    parseDeclaration();
    expectSep(";");
    parseDeclarationListPrime();
}

void Parser::parseDeclarationListPrime() {
    if (isKw("integer") || isKw("boolean") || isKw("real")) {
        prod(Rule::DeclListPrime,
             "<Declaration List Prime> -> <Declaration> ; <Declaration List Prime>");
        parseDeclaration();
        expectSep(";");
        parseDeclarationListPrime();
    } else {
        prod(Rule::DeclListPrime, "<Declaration List Prime> -> ε");
    }
}

void Parser::parseDeclaration() {
    prod(Rule::Declaration, "<Declaration> -> <Qualifier> <IDs>");
    VarType t = parseQualifier();
    parseIDsWithType(t);
}

// --- IDs for declarations: insert with type ---
void Parser::parseIDsWithType(VarType t) {
    prod(Rule::IDs, "<IDs> -> <Identifier> <IDs Prime>");

    std::string name = consumeIdentifier();
    if (!symtab_.find(name)) {
        symtab_.insert(name, t);
    } else {
        errorHere("identifier '" + name + "' already declared");
    }

    while (isSep(",")) {
        prod(Rule::IDsPrime, "<IDs Prime> -> , <IDs>");
        expectSep(",");
        name = consumeIdentifier();
        if (!symtab_.find(name)) {
            symtab_.insert(name, t);
        } else {
            errorHere("identifier '" + name + "' already declared");
        }
    }

    prod(Rule::IDsPrime, "<IDs Prime> -> ε");
}

// --- IDs for usage (e.g., get(ID1, ID2,...)) ---
void Parser::parseIDs() {
    prod(Rule::IDs, "<IDs> -> <Identifier> <IDs Prime>");
    if (tok_.type != TokenType::Identifier)
        errorHere("identifier expected");

    if (!symtab_.find(tok_.lexeme))
        errorHere("identifier '" + tok_.lexeme + "' used before declaration");

    expectIdentifier();
    parseIDsPrime();
}

void Parser::parseIDsPrime() {
    if (isSep(",")) {
        prod(Rule::IDsPrime, "<IDs Prime> -> , <IDs>");
        expectSep(",");
        parseIDs();
    } else {
        prod(Rule::IDsPrime, "<IDs Prime> -> ε");
    }
}

// ----- Statements -----
void Parser::parseStatementList() {
    skipBannerStrings();

    if (tok_.type == TokenType::EndOfFile || isSep("}")) {
        prod(Rule::StatementList, "<Statement List> -> ε");
        return;
    }

    if (isSep("{") || tok_.type == TokenType::Identifier || isKw("if") ||
        isKw("return") || isKw("put") || isKw("get") || isKw("while")) {
        prod(Rule::StatementList,
             "<Statement List> -> <Statement> <Statement List Prime>");
        parseStatement();
        parseStatementListPrime();
    } else {
        prod(Rule::StatementList, "<Statement List> -> ε");
    }
}

void Parser::parseStatementListPrime() {
    skipBannerStrings();

    if (tok_.type == TokenType::EndOfFile || isSep("}")) {
        prod(Rule::StatementListPrime, "<Statement List Prime> -> ε");
        return;
    }
    if (isSep("{") || tok_.type == TokenType::Identifier || isKw("if") ||
        isKw("return") || isKw("put") || isKw("get") || isKw("while")) {
        prod(Rule::StatementListPrime,
             "<Statement List Prime> -> <Statement> <Statement List Prime>");
        parseStatement();
        parseStatementListPrime();
    } else {
        prod(Rule::StatementListPrime, "<Statement List Prime> -> ε");
    }
}

void Parser::parseOptStatementList() {
    if (tok_.type == TokenType::EndOfFile || isSep("}")) {
        prod(Rule::StatementList, "<Statement List> -> ε");
        return;
    }
    parseStatementList();
}

void Parser::parseStatement() {
    if (tok_.type == TokenType::String) {
        // banner/comment line
        advance();
        prod(Rule::Statement, "<Statement> -> ε");
        return;
    }

    if (isSep("{")) {
        prod(Rule::Statement, "<Statement> -> <Compound>");
        parseCompound();
    } else if (tok_.type == TokenType::Identifier) {
        prod(Rule::Statement, "<Statement> -> <Assign>");
        parseAssign();
    } else if (isKw("if")) {
        prod(Rule::Statement, "<Statement> -> <If>");
        parseIf();
    } else if (isKw("return")) {
        prod(Rule::Statement, "<Statement> -> <Return>");
        parseReturn();
    } else if (isKw("put")) {
        prod(Rule::Statement, "<Statement> -> <Print>");
        parsePrint();
    } else if (isKw("get")) {
        prod(Rule::Statement, "<Statement> -> <Scan>");
        parseScan();
    } else if (isKw("while")) {
        prod(Rule::Statement, "<Statement> -> <While>");
        parseWhile();
    } else {
        errorHere("statement expected");
    }
}

void Parser::parseCompound() {
    prod(Rule::Compound, "<Compound> -> { <Statement List> }");
    expectSep("{");
    parseStatementList();
    expectSep("}");
}

void Parser::parseAssign() {
    prod(Rule::Assign, "<Assign> -> <Identifier> = <Expression> ;");

    if (!symtab_.find(tok_.lexeme))
        errorHere("identifier '" + tok_.lexeme + "' used before declaration");

    std::string name = consumeIdentifier();
    int addr = symtab_.getAddress(name);

    expectOp("=");
    parseExpression();        // leaves value on stack
    expectSep(";");

    emit("POPM", addr);       // pop result into memory
}

void Parser::parseIf() {
    prod(Rule::If,
         "<If> -> if ( <Condition> ) <Statement> <OptElse> fi");

    expectKw("if");
    expectSep("(");
    parseCondition();
    expectSep(")");

    // after Condition, TOS is 1 or 0
    int jmpzIndex = nextInstr;
    emit("JUMPZ", -1);    // patch later

    // then-part
    parseStatement();

    if (isKw("else")) {
        // jump over else
        int jumpOverElseIndex = nextInstr;
        emit("JUMP", -1);

        // false branch should come here
        code[jmpzIndex - 1].operand = nextInstr;

        expectKw("else");
        parseStatement();

        // after else
        code[jumpOverElseIndex - 1].operand = nextInstr;
    } else {
        // no else: false goes to first instruction after then
        code[jmpzIndex - 1].operand = nextInstr;
    }

    expectKw("fi");
}

void Parser::parseOptElse() {
    // grammar helper only; real codegen is done in parseIf
    if (isKw("else")) {
        expectKw("else");
        parseStatement();
    }
}

void Parser::parseReturn() {
    prod(Rule::Return,
         "<Return> -> return ; | return <Expression> ;");
    expectKw("return");
    if (isSep(";")) {
        expectSep(";");
    } else {
        parseExpression();
        expectSep(";");
    }
}

void Parser::parsePrint() {
    prod(Rule::Print, "<Print> -> put ( <Expression> ) ;");
    expectKw("put");
    expectSep("(");

    parseExpression();        // leaves value on stack
    expectSep(")");
    expectSep(";");

    emit("STDOUT");           // prints top of stack
}

void Parser::parseScan() {
    prod(Rule::Scan, "<Scan> -> get ( <IDs> ) ;");
    expectKw("get");
    expectSep("(");

    if (!symtab_.find(tok_.lexeme))
        errorHere("identifier '" + tok_.lexeme + "' used before declaration");

    std::string name = consumeIdentifier();
    expectSep(")");
    expectSep(";");

    emit("STDIN");
    emit("POPM", symtab_.getAddress(name));
}

void Parser::parseWhile() {
    prod(Rule::While,
         "<While> -> while ( <Condition> ) <Statement>");

    // label at start of loop
    int loopStart = nextInstr;
    emit("LABEL");

    expectKw("while");
    expectSep("(");
    parseCondition();
    expectSep(")");

    // jump out of loop if condition false
    int jmpzIndex = nextInstr;
    emit("JUMPZ", -1);    // patch after body

    parseStatement();     // body, usually a <Compound>

    // jump back to start of loop
    emit("JUMP", loopStart);

    // patch JUMPZ target to first instruction after the loop
    code[jmpzIndex - 1].operand = nextInstr;
}

// ----- Expressions -----
void Parser::parseCondition() {
    prod(Rule::Condition,
         "<Condition> -> <Expression> <Relop> <Expression>");
    parseExpression();
    parseRelop();
    parseExpression();

    // After both expressions, apply relational op
    switch (lastRelop_) {
        case RelopKind::LES: emit("LES"); break;
        case RelopKind::GRT: emit("GRT"); break;
        case RelopKind::LEQ: emit("LEQ"); break;
        case RelopKind::GEQ: emit("GEQ"); break;
        case RelopKind::EQ:  emit("EQU"); break;
        case RelopKind::NEQ: emit("NEQ"); break;
        default:
            errorHere("relational operator expected");
    }
    lastRelop_ = RelopKind::None;
}

void Parser::parseRelop() {
    if (isOp("==")) {
        lastRelop_ = RelopKind::EQ;
    } else if (isOp("!=")) {
        lastRelop_ = RelopKind::NEQ;
    } else if (isOp(">")) {
        lastRelop_ = RelopKind::GRT;
    } else if (isOp("<")) {
        lastRelop_ = RelopKind::LES;
    } else if (isOp(">=")) {
        lastRelop_ = RelopKind::GEQ;
    } else if (isOp("<=")) {
        lastRelop_ = RelopKind::LEQ;
    } else {
        errorHere("relational operator expected");
    }

    if (trace_.master && trace_.enabled.count(Rule::Relop)) {
        sink_->emit(std::string("<Relop> -> ") + tok_.lexeme);
    }
    echoToken();
    advance();
}

VarType Parser::parseExpression() {
    prod(Rule::Expression,
         "<Expression> -> <Term> <Expression Prime>");
    VarType t = parseTerm();
    return parseExpressionPrime(t);
}

VarType Parser::parseExpressionPrime(VarType inherited) {
    if (isOp("+")) {
        prod(Rule::ExpressionPrime,
             "<Expression Prime> -> + <Term> <Expression Prime>");
        expectOp("+");
        VarType rhs = parseTerm();

        // + 연산 타입 검사: 둘 다 integer만 허용
        if (inherited != VarType::Integer || rhs != VarType::Integer) {
            errorHere("type mismatch: '+' only allowed on integer operands");
        }

        emit("ADD");
        return parseExpressionPrime(VarType::Integer);

    } else if (isOp("-")) {
        prod(Rule::ExpressionPrime,
             "<Expression Prime> -> - <Term> <Expression Prime>");
        expectOp("-");
        VarType rhs = parseTerm();

        if (inherited != VarType::Integer || rhs != VarType::Integer) {
            errorHere("type mismatch: '-' only allowed on integer operands");
        }

        emit("SUB");
        return parseExpressionPrime(VarType::Integer);

    } else {
        prod(Rule::ExpressionPrime, "<Expression Prime> -> ε");
        return inherited;
    }
}

VarType Parser::parseTerm() {
    prod(Rule::Term, "<Term> -> <Factor> <Term Prime>");
    VarType t = parseFactor();
    return parseTermPrime(t);
}

VarType Parser::parseTermPrime(VarType inherited) {
    if (isOp("*")) {
        prod(Rule::TermPrime,
             "<Term Prime> -> * <Factor> <Term Prime>");
        expectOp("*");
        VarType rhs = parseFactor();

        if (inherited != VarType::Integer || rhs != VarType::Integer) {
            errorHere("type mismatch: '*' only allowed on integer operands");
        }

        emit("MUL");
        return parseTermPrime(VarType::Integer);

    } else if (isOp("/")) {
        prod(Rule::TermPrime,
             "<Term Prime> -> / <Factor> <Term Prime>");
        expectOp("/");
        VarType rhs = parseFactor();

        if (inherited != VarType::Integer || rhs != VarType::Integer) {
            errorHere("type mismatch: '/' only allowed on integer operands");
        }

        emit("DIV");
        return parseTermPrime(VarType::Integer);

    } else {
        prod(Rule::TermPrime, "<Term Prime> -> ε");
        return inherited;
    }
}
VarType Parser::parseFactor() {
    if (isOp("-")) {
        prod(Rule::Factor, "<Factor> -> - <Primary>");
        expectOp("-");
        // unary minus: 0 - <Primary>
        emit("PUSHI", 0);
        VarType t = parsePrimary();

        if (t != VarType::Integer) {
            errorHere("unary '-' only allowed on integer expressions");
        }

        emit("SUB");
        return VarType::Integer;
    } else {
        prod(Rule::Factor, "<Factor> -> <Primary>");
        return parsePrimary();
    }
}


VarType Parser::parsePrimary() {
    if (tok_.type == TokenType::Identifier) {
        prod(Rule::Primary,
             "<Primary> -> <Identifier> <Primary Prime>");

        if (!symtab_.find(tok_.lexeme))
            errorHere("identifier '" + tok_.lexeme + "' used before declaration");

        // ★ 여기: 타입도 같이 가져오기
        VarType t = symtab_.getType(tok_.lexeme);
        int addr  = symtab_.getAddress(tok_.lexeme);

        emit("PUSHM", addr);
        expectIdentifier();
        parsePrimaryPrime();

        return t;   // ← 이 identifier의 타입을 돌려줌

    } else if (tok_.type == TokenType::Integer) {
        prod(Rule::Primary, "<Primary> -> <Integer>");
        int value = std::stoi(tok_.lexeme);
        emit("PUSHI", value);
        echoToken();
        advance();

        return VarType::Integer;

    } else if (tok_.type == TokenType::Real) {
        // simplified Rat25F disallows real arithmetic in A3
        errorHere("real literal not allowed in this assignment");
        return VarType::Integer; // 도달 안 하지만 컴파일러용

    } else if (isSep("(")) {
        prod(Rule::Primary, "<Primary> -> ( <Expression> )");
        expectSep("(");
        VarType inner = parseExpression();  // ★ 내부 식 타입 받아오기
        expectSep(")");
        return inner;

    } else if ((tok_.lexeme == "true" || tok_.lexeme == "false") &&
               (tok_.type == TokenType::Identifier ||
                tok_.type == TokenType::Keyword)) {
        // bare true/false as booleans
        prod(Rule::Primary, "<Primary> -> true | false");
        int value = (tok_.lexeme == "true") ? 1 : 0;
        emit("PUSHI", value);
        echoToken();
        advance();

        return VarType::Boolean;

    } else if (tok_.type == TokenType::String) {
        // handle string literals in expressions, e.g. put("true");
        prod(Rule::Primary, "<Primary> -> <String>");
        std::string s = tok_.lexeme;
        if (!s.empty() && s.front() == '"' && s.back() == '"' && s.size() >= 2) {
            s = s.substr(1, s.size() - 2);
        }

        if (s == "true") {
            emit("PUSHI", 1);
            echoToken();
            advance();
            return VarType::Boolean;
        } else if (s == "false") {
            emit("PUSHI", 0);
            echoToken();
            advance();
            return VarType::Boolean;
        } else {
            // For A3 we don't actually support printing arbitrary strings,
            // so just push 0 as a dummy value.
            emit("PUSHI", 0);
            echoToken();
            advance();
            return VarType::Integer;
        }

    } else {
        errorHere("primary expected");
        return VarType::Integer; // 도달 안 해야 하지만 안전용
    }
}


void Parser::parsePrimaryPrime() {
    if (isSep("(")) {
        // function call – not really used in simplified A3, so just parse arguments
        prod(Rule::PrimaryPrime, "<Primary Prime> -> ( <IDs> )");
        expectSep("(");
        parseIDs();
        expectSep(")");
    } else {
        prod(Rule::PrimaryPrime, "<Primary Prime> -> ε");
    }
}

// ---------- Comment handling ----------
void Parser::skipDocStrings() {
    while (tok_.type == TokenType::String) {
        echoToken();
        advance();
    }
}

void Parser::skipBannerStrings() {
    while (tok_.type == TokenType::String) {
        // do NOT echo; banners should be invisible in output
        advance();
    }
}

// ---------- Code emission ----------
void Parser::emit(const std::string& op) {
    code.push_back({ op, -1 });
    nextInstr++;
}

void Parser::emit(const std::string& op, int val) {
    code.push_back({ op, val });
    nextInstr++;
}

// ---------- Dumpers for main.cpp ----------
void Parser::dumpAssembly(std::ostream& out) const {
    out << "One Possible Assembly Code Listing\n\n";
    for (std::size_t i = 0; i < code.size(); ++i) {
        out << (i + 1) << "    " << code[i].op;
        if (code[i].operand != -1) {
            out << "    " << code[i].operand;
        }
        out << "\n";
    }
    out << "\n";
}

void Parser::dumpSymbolTable(std::ostream& out) const {
    out << "Symbol Table\n\n";
    symtab_.print(out);   // prints header + rows
}

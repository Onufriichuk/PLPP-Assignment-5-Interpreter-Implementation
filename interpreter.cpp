#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdlib>
#include <functional>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

class InterpreterError : public std::runtime_error {
public:
    explicit InterpreterError(const std::string& message) : std::runtime_error(message) {}
};

enum class TokenType {
    Number, Identifier,
    Plus, Minus, Star, Slash,
    LeftParen, RightParen,
    LeftBrace, RightBrace,
    Comma, Equal,
    KeywordVar, KeywordDef,
    End
};

struct Token {
    TokenType type;
    std::string text;
    double numberValue = 0.0;
};

class Lexer {
private:
    std::string input;
    std::size_t pos = 0;

    char current() const {
        return pos < input.size() ? input[pos] : '\0';
    }

    char peek() const {
        return pos + 1 < input.size() ? input[pos + 1] : '\0';
    }

    void skipWhitespace() {
        while (std::isspace(static_cast<unsigned char>(current()))) {
            ++pos;
        }
    }

public:
    explicit Lexer(std::string source) : input(std::move(source)) {}

    std::vector<Token> tokenize() {
        std::vector<Token> tokens;

        while (true) {
            skipWhitespace();
            const char ch = current();

            if (ch == '\0') {
                tokens.push_back({TokenType::End, ""});
                return tokens;
            }

            if (std::isdigit(static_cast<unsigned char>(ch)) ||
                (ch == '.' && std::isdigit(static_cast<unsigned char>(peek())))) {
                const std::size_t start = pos;
                bool dotSeen = false;

                while (std::isdigit(static_cast<unsigned char>(current())) || current() == '.') {
                    if (current() == '.') {
                        if (dotSeen) {
                            throw InterpreterError("Invalid number format");
                        }
                        dotSeen = true;
                    }
                    ++pos;
                }

                const std::string text = input.substr(start, pos - start);
                tokens.push_back({TokenType::Number, text, std::stod(text)});
                continue;
            }

            if (std::isalpha(static_cast<unsigned char>(ch)) || ch == '_') {
                const std::size_t start = pos;
                while (std::isalnum(static_cast<unsigned char>(current())) || current() == '_') {
                    ++pos;
                }

                const std::string text = input.substr(start, pos - start);
                if (text == "var") {
                    tokens.push_back({TokenType::KeywordVar, text});
                } else if (text == "def") {
                    tokens.push_back({TokenType::KeywordDef, text});
                } else {
                    tokens.push_back({TokenType::Identifier, text});
                }
                continue;
            }

            ++pos;
            switch (ch) {
                case '+': tokens.push_back({TokenType::Plus, "+"}); break;
                case '-': tokens.push_back({TokenType::Minus, "-"}); break;
                case '*': tokens.push_back({TokenType::Star, "*"}); break;
                case '/': tokens.push_back({TokenType::Slash, "/"}); break;
                case '(': tokens.push_back({TokenType::LeftParen, "("}); break;
                case ')': tokens.push_back({TokenType::RightParen, ")"}); break;
                case '{': tokens.push_back({TokenType::LeftBrace, "{"}); break;
                case '}': tokens.push_back({TokenType::RightBrace, "}"}); break;
                case ',': tokens.push_back({TokenType::Comma, ","}); break;
                case '=': tokens.push_back({TokenType::Equal, "="}); break;
                default:
                    throw InterpreterError(std::string("Unexpected character: ") + ch);
            }
        }
    }
};

struct Environment {
    std::map<std::string, double> values;
    std::shared_ptr<const Environment> parent;

    explicit Environment(std::shared_ptr<const Environment> parentEnv = nullptr)
        : parent(std::move(parentEnv)) {}

    bool containsLocal(const std::string& name) const {
        return values.find(name) != values.end();
    }

    double get(const std::string& name) const {
        const auto it = values.find(name);
        if (it != values.end()) {
            return it->second;
        }
        if (parent) {
            return parent->get(name);
        }
        throw InterpreterError("Unknown variable: " + name);
    }
};

class Interpreter;

class Expr {
public:
    virtual ~Expr() = default;
    virtual double evaluate(const Interpreter& interpreter,
                            const std::shared_ptr<const Environment>& env) const = 0;
};

using ExprPtr = std::shared_ptr<const Expr>;

class NumberExpr final : public Expr {
private:
    double value;
public:
    explicit NumberExpr(double value) : value(value) {}

    double evaluate(const Interpreter&,
                    const std::shared_ptr<const Environment>&) const override {
        return value;
    }
};

class VariableExpr final : public Expr {
private:
    std::string name;
public:
    explicit VariableExpr(std::string name) : name(std::move(name)) {}

    double evaluate(const Interpreter&,
                    const std::shared_ptr<const Environment>& env) const override {
        return env->get(name);
    }
};

class UnaryExpr final : public Expr {
private:
    TokenType op;
    ExprPtr operand;
public:
    UnaryExpr(TokenType op, ExprPtr operand)
        : op(op), operand(std::move(operand)) {}

    double evaluate(const Interpreter& interpreter,
                    const std::shared_ptr<const Environment>& env) const override;
};

class BinaryExpr final : public Expr {
private:
    ExprPtr left;
    TokenType op;
    ExprPtr right;
public:
    BinaryExpr(ExprPtr left, TokenType op, ExprPtr right)
        : left(std::move(left)), op(op), right(std::move(right)) {}

    double evaluate(const Interpreter& interpreter,
                    const std::shared_ptr<const Environment>& env) const override;
};

class CallExpr final : public Expr {
private:
    std::string functionName;
    std::vector<ExprPtr> arguments;
public:
    CallExpr(std::string functionName, std::vector<ExprPtr> arguments)
        : functionName(std::move(functionName)), arguments(std::move(arguments)) {}

    double evaluate(const Interpreter& interpreter,
                    const std::shared_ptr<const Environment>& env) const override;
};

class IntegralExpr final : public Expr {
private:
    std::string functionName;
    ExprPtr lower;
    ExprPtr upper;
public:
    IntegralExpr(std::string functionName, ExprPtr lower, ExprPtr upper)
        : functionName(std::move(functionName)), lower(std::move(lower)), upper(std::move(upper)) {}

    double evaluate(const Interpreter& interpreter,
                    const std::shared_ptr<const Environment>& env) const override;
};

struct FunctionDefinition {
    std::vector<std::string> parameters;
    ExprPtr body;
};

class Parser {
public:
    enum class StatementKind { Expression, VariableDeclaration, FunctionDefinition };

    struct Statement {
        StatementKind kind;
        std::string name;
        std::vector<std::string> parameters;
        ExprPtr expression;
    };

private:
    std::vector<Token> tokens;
    std::size_t currentIndex = 0;

    const Token& current() const {
        return tokens[currentIndex];
    }

    bool check(TokenType type) const {
        return current().type == type;
    }

    const Token& advance() {
        if (!check(TokenType::End)) {
            ++currentIndex;
        }
        return tokens[currentIndex - 1];
    }

    bool match(TokenType type) {
        if (check(type)) {
            advance();
            return true;
        }
        return false;
    }

    const Token& consume(TokenType type, const std::string& message) {
        if (!check(type)) {
            throw InterpreterError(message + "; got '" + current().text + "'");
        }
        return advance();
    }

    ExprPtr parseExpression() {
        return parseAddition();
    }

    ExprPtr parseAddition() {
        ExprPtr expression = parseMultiplication();

        while (check(TokenType::Plus) || check(TokenType::Minus)) {
            const TokenType op = advance().type;
            ExprPtr right = parseMultiplication();
            expression = std::make_shared<BinaryExpr>(expression, op, right);
        }

        return expression;
    }

    ExprPtr parseMultiplication() {
        ExprPtr expression = parseUnary();

        while (check(TokenType::Star) || check(TokenType::Slash)) {
            const TokenType op = advance().type;
            ExprPtr right = parseUnary();
            expression = std::make_shared<BinaryExpr>(expression, op, right);
        }

        return expression;
    }

    ExprPtr parseUnary() {
        if (match(TokenType::Plus)) {
            return std::make_shared<UnaryExpr>(TokenType::Plus, parseUnary());
        }
        if (match(TokenType::Minus)) {
            return std::make_shared<UnaryExpr>(TokenType::Minus, parseUnary());
        }
        return parsePrimary();
    }

    ExprPtr parsePrimary() {
        if (match(TokenType::Number)) {
            return std::make_shared<NumberExpr>(tokens[currentIndex - 1].numberValue);
        }

        if (match(TokenType::Identifier)) {
            const std::string name = tokens[currentIndex - 1].text;

            if (!match(TokenType::LeftParen)) {
                return std::make_shared<VariableExpr>(name);
            }

            if (name == "integral") {
                const Token& functionToken = consume(
                    TokenType::Identifier,
                    "integral expects a function name as its first argument"
                );
                consume(TokenType::Comma, "Expected ',' after function name in integral");
                ExprPtr lower = parseExpression();
                consume(TokenType::Comma, "Expected ',' after lower bound in integral");
                ExprPtr upper = parseExpression();
                consume(TokenType::RightParen, "Expected ')' after integral arguments");
                return std::make_shared<IntegralExpr>(functionToken.text, lower, upper);
            }

            std::vector<ExprPtr> arguments;
            if (!check(TokenType::RightParen)) {
                do {
                    arguments.push_back(parseExpression());
                } while (match(TokenType::Comma));
            }
            consume(TokenType::RightParen, "Expected ')' after function arguments");
            return std::make_shared<CallExpr>(name, arguments);
        }

        if (match(TokenType::LeftParen)) {
            ExprPtr expression = parseExpression();
            consume(TokenType::RightParen, "Expected ')' after expression");
            return expression;
        }

        throw InterpreterError("Expected a number, variable, function call, or parenthesized expression");
    }

public:
    explicit Parser(std::vector<Token> inputTokens) : tokens(std::move(inputTokens)) {}

    Statement parseStatement() {
        if (match(TokenType::KeywordVar)) {
            const std::string name = consume(TokenType::Identifier, "Expected variable name after 'var'").text;
            consume(TokenType::Equal, "Expected '=' after variable name");
            ExprPtr expression = parseExpression();
            consume(TokenType::End, "Unexpected text after variable declaration");
            return {StatementKind::VariableDeclaration, name, {}, expression};
        }

        if (match(TokenType::KeywordDef)) {
            const std::string name = consume(TokenType::Identifier, "Expected function name after 'def'").text;
            consume(TokenType::LeftParen, "Expected '(' after function name");

            std::vector<std::string> parameters;
            if (!check(TokenType::RightParen)) {
                do {
                    const std::string parameter = consume(
                        TokenType::Identifier,
                        "Expected parameter name"
                    ).text;

                    if (std::find(parameters.begin(), parameters.end(), parameter) != parameters.end()) {
                        throw InterpreterError("Duplicate parameter: " + parameter);
                    }
                    parameters.push_back(parameter);
                } while (match(TokenType::Comma));
            }

            consume(TokenType::RightParen, "Expected ')' after parameter list");
            consume(TokenType::LeftBrace, "Expected '{' before function body");
            ExprPtr body = parseExpression();
            consume(TokenType::RightBrace, "Expected '}' after function body");
            consume(TokenType::End, "Unexpected text after function definition");
            return {StatementKind::FunctionDefinition, name, parameters, body};
        }

        ExprPtr expression = parseExpression();
        consume(TokenType::End, "Unexpected text after expression");
        return {StatementKind::Expression, "", {}, expression};
    }
};

class Interpreter {
private:
    std::shared_ptr<Environment> globalEnvironment = std::make_shared<Environment>();
    std::map<std::string, FunctionDefinition> userFunctions;

    static void requireArgumentCount(const std::string& name,
                                     std::size_t actual,
                                     std::size_t expected) {
        if (actual != expected) {
            std::ostringstream message;
            message << name << " expects " << expected << " argument(s), got " << actual;
            throw InterpreterError(message.str());
        }
    }

public:
    bool hasFunction(const std::string& name) const {
        return name == "pow" || name == "abs" || name == "max" || name == "min" ||
               userFunctions.find(name) != userFunctions.end();
    }

    double callFunction(const std::string& name,
                        const std::vector<double>& arguments,
                        const std::shared_ptr<const Environment>& callerEnvironment) const {
        (void)callerEnvironment;

        if (name == "pow") {
            requireArgumentCount(name, arguments.size(), 2);
            return std::pow(arguments[0], arguments[1]);
        }
        if (name == "abs") {
            requireArgumentCount(name, arguments.size(), 1);
            return std::abs(arguments[0]);
        }
        if (name == "max") {
            requireArgumentCount(name, arguments.size(), 2);
            return std::max(arguments[0], arguments[1]);
        }
        if (name == "min") {
            requireArgumentCount(name, arguments.size(), 2);
            return std::min(arguments[0], arguments[1]);
        }

        const auto functionIt = userFunctions.find(name);
        if (functionIt == userFunctions.end()) {
            throw InterpreterError("Unknown function: " + name);
        }

        const FunctionDefinition& function = functionIt->second;
        requireArgumentCount(name, arguments.size(), function.parameters.size());

        auto localEnvironment = std::make_shared<Environment>(globalEnvironment);
        for (std::size_t i = 0; i < function.parameters.size(); ++i) {
            localEnvironment->values.emplace(function.parameters[i], arguments[i]);
        }

        return function.body->evaluate(*this, localEnvironment);
    }

    double integrate(const std::string& functionName,
                     double lower,
                     double upper,
                     const std::shared_ptr<const Environment>& env) const {
        if (!hasFunction(functionName)) {
            throw InterpreterError("Unknown function in integral: " + functionName);
        }

        constexpr int steps = 1000;
        if (lower == upper) {
            return 0.0;
        }

        const double step = (upper - lower) / static_cast<double>(steps);
        double total = 0.5 * (
            callFunction(functionName, {lower}, env) +
            callFunction(functionName, {upper}, env)
        );

        for (int i = 1; i < steps; ++i) {
            const double x = lower + i * step;
            total += callFunction(functionName, {x}, env);
        }

        return total * step;
    }

    std::string execute(const std::string& line) {
        Lexer lexer(line);
        Parser parser(lexer.tokenize());
        const Parser::Statement statement = parser.parseStatement();

        switch (statement.kind) {
            case Parser::StatementKind::VariableDeclaration: {
                if (globalEnvironment->containsLocal(statement.name)) {
                    throw InterpreterError(
                        "Variable '" + statement.name + "' is immutable and cannot be redefined"
                    );
                }
                if (hasFunction(statement.name)) {
                    throw InterpreterError("Name already used by a function: " + statement.name);
                }

                const double value = statement.expression->evaluate(*this, globalEnvironment);
                globalEnvironment->values.emplace(statement.name, value);
                return "";
            }

            case Parser::StatementKind::FunctionDefinition: {
                if (userFunctions.find(statement.name) != userFunctions.end() ||
                    statement.name == "pow" || statement.name == "abs" ||
                    statement.name == "max" || statement.name == "min" ||
                    statement.name == "integral") {
                    throw InterpreterError("Function already exists: " + statement.name);
                }
                if (globalEnvironment->containsLocal(statement.name)) {
                    throw InterpreterError("Name already used by a variable: " + statement.name);
                }

                userFunctions.emplace(
                    statement.name,
                    FunctionDefinition{statement.parameters, statement.expression}
                );
                return "";
            }

            case Parser::StatementKind::Expression: {
                const double value = statement.expression->evaluate(*this, globalEnvironment);
                std::ostringstream output;
                output << std::setprecision(12) << value;
                return output.str();
            }
        }

        throw InterpreterError("Unknown statement type");
    }
};

double UnaryExpr::evaluate(const Interpreter& interpreter,
                           const std::shared_ptr<const Environment>& env) const {
    const double value = operand->evaluate(interpreter, env);
    if (op == TokenType::Plus) {
        return value;
    }
    if (op == TokenType::Minus) {
        return -value;
    }
    throw InterpreterError("Unsupported unary operator");
}

double BinaryExpr::evaluate(const Interpreter& interpreter,
                            const std::shared_ptr<const Environment>& env) const {
    const double leftValue = left->evaluate(interpreter, env);
    const double rightValue = right->evaluate(interpreter, env);

    switch (op) {
        case TokenType::Plus: return leftValue + rightValue;
        case TokenType::Minus: return leftValue - rightValue;
        case TokenType::Star: return leftValue * rightValue;
        case TokenType::Slash:
            if (std::abs(rightValue) < 1e-15) {
                throw InterpreterError("Division by zero");
            }
            return leftValue / rightValue;
        default:
            throw InterpreterError("Unsupported binary operator");
    }
}

double CallExpr::evaluate(const Interpreter& interpreter,
                          const std::shared_ptr<const Environment>& env) const {
    std::vector<double> values;
    values.reserve(arguments.size());
    for (const ExprPtr& argument : arguments) {
        values.push_back(argument->evaluate(interpreter, env));
    }
    return interpreter.callFunction(functionName, values, env);
}

double IntegralExpr::evaluate(const Interpreter& interpreter,
                              const std::shared_ptr<const Environment>& env) const {
    const double lowerValue = lower->evaluate(interpreter, env);
    const double upperValue = upper->evaluate(interpreter, env);
    return interpreter.integrate(functionName, lowerValue, upperValue, env);
}

int main() {
    Interpreter interpreter;
    std::string line;

    while (std::getline(std::cin, line)) {
        if (line == "exit" || line == "quit") {
            break;
        }
        if (line.find_first_not_of(" \t\r\n") == std::string::npos) {
            continue;
        }

        try {
            const std::string result = interpreter.execute(line);
            if (!result.empty()) {
                std::cout << result << '\n';
            }
        } catch (const std::exception& error) {
            std::cout << "Error: " << error.what() << '\n';
        }
    }

    return EXIT_SUCCESS;
}

#include "RPN.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <stack>
#include <stdexcept>
#include <string>
#include <utility>

namespace {
constexpr int kPrecOr = 1;
constexpr int kPrecAnd = 2;
constexpr int kPrecNot = 3;
constexpr int kPrecCmp = 4;
constexpr int kPrecAdd = 5;
constexpr int kPrecMul = 6;
constexpr double kEpsilon = 1e-9;

int GetPrecedence(const std::string& op) noexcept
{
    if (op == "OR") {
        return kPrecOr;
    }
    if (op == "AND") {
        return kPrecAnd;
    }
    if (op == "NOT") {
        return kPrecNot;
    }
    if (op == "=" || op == "==" || op == "!=" || op == "<>" || op == "<" || op == ">" || op == "<="
        || op == ">=") {
        return kPrecCmp;
    }
    if (op == "+" || op == "-") {
        return kPrecAdd;
    }
    if (op == "*" || op == "/") {
        return kPrecMul;
    }
    return 0;
}

struct EvalValue
{
    bool isNumeric = false;
    double numVal = 0.0;
    std::string strVal;
};
} // namespace

std::vector<RPNToken> RPNEvaluator::Tokenize(const std::string& expr)
{
    std::vector<RPNToken> tokens;
    size_t i = 0;
    while (i < expr.size()) {
        if (std::isspace(static_cast<unsigned char>(expr[i])) != 0) {
            ++i;
            continue;
        }
        if (expr[i] == '(') {
            tokens.push_back({RPNTokenType::LPAREN, "("});
            ++i;
        } else if (expr[i] == ')') {
            tokens.push_back({RPNTokenType::RPAREN, ")"});
            ++i;
        } else if (expr[i] == '\'' || expr[i] == '"') {
            char quote = expr[i++];
            std::string s;
            while (i < expr.size() && expr[i] != quote) {
                s += expr[i++];
            }
            if (i >= expr.size()) {
                throw std::runtime_error("Unterminated string literal in WHERE expression");
            }
            ++i;
            tokens.push_back({RPNTokenType::STRING, std::move(s)});
        } else if (std::isdigit(static_cast<unsigned char>(expr[i])) != 0
                   || (expr[i] == '-'
                       && (tokens.empty() || tokens.back().type == RPNTokenType::OPERATOR
                           || tokens.back().type == RPNTokenType::LPAREN)
                       && i + 1 < expr.size()
                       && std::isdigit(static_cast<unsigned char>(expr[i + 1])) != 0)) {
            std::string num;
            num += expr[i++];
            while (i < expr.size()
                   && (std::isdigit(static_cast<unsigned char>(expr[i])) != 0 || expr[i] == '.')) {
                num += expr[i++];
            }
            tokens.push_back({RPNTokenType::NUMBER, std::move(num)});
        } else if (std::string("=!<>+-*/").find(expr[i]) != std::string::npos) {
            std::string op(1, expr[i++]);
            if (i < expr.size() && (expr[i] == '=' || expr[i] == '>')) {
                if ((op == "!" && expr[i] == '=')
                    || (op == "<" && (expr[i] == '=' || expr[i] == '>'))
                    || (op == ">" && expr[i] == '=') || (op == "=" && expr[i] == '=')) {
                    op += expr[i++];
                }
            }
            tokens.push_back({RPNTokenType::OPERATOR, std::move(op)});
        } else if (std::isalpha(static_cast<unsigned char>(expr[i])) != 0 || expr[i] == '_') {
            std::string id;
            while (i < expr.size()
                   && (std::isalnum(static_cast<unsigned char>(expr[i])) != 0 || expr[i] == '_')) {
                id += expr[i++];
            }
            std::string up = id;
            std::ranges::transform(
                up, up.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
            if (up == "AND" || up == "OR" || up == "NOT") {
                tokens.push_back({RPNTokenType::OPERATOR, std::move(up)});
            } else {
                tokens.push_back({RPNTokenType::IDENTIFIER, std::move(id)});
            }
        } else {
            throw std::invalid_argument(std::string("Unexpected character in WHERE expression: ")
                                        + expr[i]);
        }
    }
    return tokens;
}

std::vector<RPNToken> RPNEvaluator::ToRPN(const std::vector<RPNToken>& tokens)
{
    std::vector<RPNToken> output;
    std::stack<RPNToken> op_stack;

    for (const auto& token : tokens) {
        if (token.type == RPNTokenType::NUMBER || token.type == RPNTokenType::STRING
            || token.type == RPNTokenType::IDENTIFIER) {
            output.push_back(token);
        } else if (token.type == RPNTokenType::OPERATOR) {
            const bool is_right_assoc = (token.text == "NOT");
            while (!op_stack.empty() && op_stack.top().type == RPNTokenType::OPERATOR) {
                const int top_prec = GetPrecedence(op_stack.top().text);
                const int cur_prec = GetPrecedence(token.text);
                if ((!is_right_assoc && top_prec >= cur_prec) || (is_right_assoc && top_prec > cur_prec)) {
                    output.push_back(op_stack.top());
                    op_stack.pop();
                } else {
                    break;
                }
            }
            op_stack.push(token);
        } else if (token.type == RPNTokenType::LPAREN) {
            op_stack.push(token);
        } else if (token.type == RPNTokenType::RPAREN) {
            while (!op_stack.empty() && op_stack.top().type != RPNTokenType::LPAREN) {
                output.push_back(op_stack.top());
                op_stack.pop();
            }
            if (op_stack.empty()) {
                throw std::runtime_error("Mismatched parentheses in WHERE expression");
            }
            op_stack.pop();
        }
    }

    while (!op_stack.empty()) {
        if (op_stack.top().type == RPNTokenType::LPAREN) {
            throw std::runtime_error("Mismatched parentheses in WHERE expression");
        }
        output.push_back(op_stack.top());
        op_stack.pop();
    }

    if (!tokens.empty() && output.empty()) {
        throw std::runtime_error("Empty expression inside parentheses in WHERE");
    }
    return output;
}

bool RPNEvaluator::Evaluate(const std::vector<RPNToken>& rpn, const Row& row, const Table& table)
{
    if (rpn.empty()) {
        return true;
    }
    std::stack<EvalValue> st;

    for (const auto& token : rpn) {
        if (token.type == RPNTokenType::NUMBER) {
            size_t pos = 0;
            double val = std::stod(token.text, &pos);
            if (pos != token.text.size()) {
                throw std::runtime_error("Invalid numeric literal in WHERE: " + token.text);
            }
            st.push({true, val, token.text});
        } else if (token.type == RPNTokenType::STRING) {
            st.push({false, 0.0, token.text});
        } else if (token.type == RPNTokenType::IDENTIFIER) {
            int col_idx = table.GetColumnIndex(token.text);
            if (col_idx < 0) {
                throw std::runtime_error("Unknown column in WHERE: " + token.text);
            }
            const auto& f = row.Fields()[static_cast<size_t>(col_idx)];
            if (f->GetType() == FieldType::INTEGER) {
                st.push({true, f->ToDouble(), f->ToString()});
            } else {
                st.push({false, 0.0, f->ToString()});
            }
        } else if (token.type == RPNTokenType::OPERATOR) {
            const std::string& op = token.text;
            if (op == "NOT") {
                if (st.empty()) {
                    throw std::runtime_error("Invalid RPN expression for NOT");
                }
                EvalValue a = std::move(st.top());
                st.pop();
                const bool truthy = a.isNumeric ? (a.numVal != 0.0) : !a.strVal.empty();
                st.push({true, truthy ? 0.0 : 1.0, ""});
                continue;
            }

            if (st.size() < 2) {
                throw std::runtime_error("Invalid WHERE expression near operator: " + op);
            }
            EvalValue right = std::move(st.top());
            st.pop();
            EvalValue left = std::move(st.top());
            st.pop();

            if (op == "+" || op == "-" || op == "*" || op == "/") {
                if (!left.isNumeric || !right.isNumeric) {
                    throw std::runtime_error("Arithmetic operator requires numeric operands: "
                                             + op);
                }
                if (op == "+") {
                    st.push({true, left.numVal + right.numVal, ""});
                } else if (op == "-") {
                    st.push({true, left.numVal - right.numVal, ""});
                } else if (op == "*") {
                    st.push({true, left.numVal * right.numVal, ""});
                } else {
                    if (std::abs(right.numVal) < kEpsilon) {
                        throw std::runtime_error("Division by zero in WHERE");
                    }
                    st.push({true, left.numVal / right.numVal, ""});
                }
            } else if (op == "AND") {
                const bool lhs = left.isNumeric ? (left.numVal != 0.0) : !left.strVal.empty();
                const bool rhs = right.isNumeric ? (right.numVal != 0.0) : !right.strVal.empty();
                st.push({true, (lhs && rhs) ? 1.0 : 0.0, ""});
            } else if (op == "OR") {
                const bool lhs = left.isNumeric ? (left.numVal != 0.0) : !left.strVal.empty();
                const bool rhs = right.isNumeric ? (right.numVal != 0.0) : !right.strVal.empty();
                st.push({true, (lhs || rhs) ? 1.0 : 0.0, ""});
            } else {
                bool res = false;
                if (left.isNumeric && right.isNumeric) {
                    if (op == "=" || op == "==") {
                        res = (std::abs(left.numVal - right.numVal) < kEpsilon);
                    } else if (op == "!=" || op == "<>") {
                        res = (std::abs(left.numVal - right.numVal) >= kEpsilon);
                    } else if (op == "<") {
                        res = (left.numVal < right.numVal);
                    } else if (op == ">") {
                        res = (left.numVal > right.numVal);
                    } else if (op == "<=") {
                        res = (left.numVal <= right.numVal);
                    } else if (op == ">=") {
                        res = (left.numVal >= right.numVal);
                    }
                } else {
                    if (op == "=" || op == "==") {
                        res = (left.strVal == right.strVal);
                    } else if (op == "!=" || op == "<>") {
                        res = (left.strVal != right.strVal);
                    } else if (op == "<") {
                        res = (left.strVal < right.strVal);
                    } else if (op == ">") {
                        res = (left.strVal > right.strVal);
                    } else if (op == "<=") {
                        res = (left.strVal <= right.strVal);
                    } else if (op == ">=") {
                        res = (left.strVal >= right.strVal);
                    }
                }
                st.push({true, res ? 1.0 : 0.0, ""});
            }
        }
    }

    if (st.size() != 1) {
        throw std::runtime_error("Malformed WHERE expression");
    }
    return st.top().isNumeric ? (st.top().numVal != 0.0) : !st.top().strVal.empty();
}

bool RPNEvaluator::EvaluateExpression(const std::string& expr, const Row& row, const Table& table)
{
    if (expr.empty()) {
        return true;
    }
    auto tokens = Tokenize(expr);
    auto rpn = ToRPN(tokens);
    return Evaluate(rpn, row, table);
}
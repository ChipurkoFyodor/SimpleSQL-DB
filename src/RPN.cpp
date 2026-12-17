#include "RPN.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <stack>
#include <stdexcept>

namespace {
    int GetPrecedence(const std::string& op) noexcept {
    if (op == "OR") {
        return 1;
    }
    if (op == "AND") {
        return 2;
    }
    if (op == "NOT") {
        return 3;
    }
    if (op == "=" || op == "==" || op == "!=" || op == "<>" || op == "<" || op == ">" ||
        op == "<=" || op == ">=") {
        return 4;
    }
    if (op == "+" || op == "-") {
        return 5;
    }
    if (op == "*" || op == "/") {
        return 6;
    }
    return 0;
    }
} // namespace

std::vector<RPNToken> RPNEvaluator::Tokenize(const std::string& expr) {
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
            if (i < expr.size()) {
                ++i;
            }
            tokens.push_back({RPNTokenType::STRING, s});
        } else if (
            std::isdigit(static_cast<unsigned char>(expr[i])) != 0 ||
            (expr[i] == '-' &&
             (tokens.empty() || tokens.back().type == RPNTokenType::OPERATOR ||
              tokens.back().type == RPNTokenType::LPAREN) &&
             i + 1 < expr.size() && std::isdigit(static_cast<unsigned char>(expr[i + 1])) != 0)) {
            std::string num;
            num += expr[i++];
            while (i < expr.size() &&
                   (std::isdigit(static_cast<unsigned char>(expr[i])) != 0 || expr[i] == '.')) {
                num += expr[i++];
            }
            tokens.push_back({RPNTokenType::NUMBER, num});
        } else if (std::string("=!<>+-*/").find(expr[i]) != std::string::npos) {
            std::string op(1, expr[i++]);
            if (i < expr.size() && (expr[i] == '=' || expr[i] == '>')) {
                if ((op == "!" && expr[i] == '=') ||
                    (op == "<" && (expr[i] == '=' || expr[i] == '>')) ||
                    (op == ">" && expr[i] == '=') || (op == "=" && expr[i] == '=')) {
                    op += expr[i++];
                }
            }
            tokens.push_back({RPNTokenType::OPERATOR, op});
        } else {
            std::string id;
            while (i < expr.size() &&
                   (std::isalnum(static_cast<unsigned char>(expr[i])) != 0 || expr[i] == '_')) {
                id += expr[i++];
            }
            std::string up = id;
            std::ranges::transform(up.begin(), up.end(), up.begin(), [](unsigned char c) {
                return static_cast<char>(std::toupper(c));
            });
            if (up == "AND" || up == "OR" || up == "NOT") {
                tokens.push_back({RPNTokenType::OPERATOR, up});
            } else {
                tokens.push_back({RPNTokenType::IDENTIFIER, id});
            }
        }
    }
    return tokens;
}

std::vector<RPNToken> RPNEvaluator::ToRPN(const std::vector<RPNToken>& tokens) {
    std::vector<RPNToken> output;
    std::stack<RPNToken> op_stack;

    for (const auto& token : tokens) {
        if (token.type == RPNTokenType::NUMBER || token.type == RPNTokenType::STRING ||
            token.type == RPNTokenType::IDENTIFIER) {
            output.push_back(token);
        } else if (token.type == RPNTokenType::OPERATOR) {
            while (!op_stack.empty() && op_stack.top().type == RPNTokenType::OPERATOR &&
                   GetPrecedence(op_stack.top().text) >= GetPrecedence(token.text)) {
                output.push_back(op_stack.top());
                op_stack.pop();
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
    return output;
}

namespace {
struct EvalValue {
    bool is_numeric;
    double num_val;
    std::string str_val;
};
}  // namespace

bool RPNEvaluator::Evaluate(const std::vector<RPNToken>& rpn, const Row& row, const Table& table) {
    if (rpn.empty()) {
        return true;
    }
    std::stack<EvalValue> st;

    for (const auto& token : rpn) {
        if (token.type == RPNTokenType::NUMBER) {
            st.push({true, std::stod(token.text), token.text});
        } else if (token.type == RPNTokenType::STRING) {
            st.push({false, 0.0, token.text});
        } else if (token.type == RPNTokenType::IDENTIFIER) {
            int col_idx = table.GetColumnIndex(token.text);
            if (col_idx < 0) {
                throw std::runtime_error("Unknown column in WHERE: " + token.text);
            }
            const auto& f = row.Fields()[col_idx];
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
                EvalValue a = st.top();
                st.pop();
                st.push({true, (a.num_val == 0.0) ? 1.0 : 0.0, ""});
                continue;
            }

            if (st.size() < 2) {
                throw std::runtime_error("Invalid WHERE expression near operator: " + op);
            }
            EvalValue right = st.top();
            st.pop();
            EvalValue left = st.top();
            st.pop();

            if (op == "+") {
                st.push({true, left.num_val + right.num_val, ""});
            } else if (op == "-") {
                st.push({true, left.num_val - right.num_val, ""});
            } else if (op == "*") {
                st.push({true, left.num_val * right.num_val, ""});
            } else if (op == "/") {
                if (std::abs(right.num_val) < 1e-9) {
                    throw std::runtime_error("Division by zero in WHERE");
                }
                st.push({true, left.num_val / right.num_val, ""});
            } else if (op == "AND") {
                st.push({true, (left.num_val != 0.0 && right.num_val != 0.0) ? 1.0 : 0.0, ""});
            } else if (op == "OR") {
                st.push({true, (left.num_val != 0.0 || right.num_val != 0.0) ? 1.0 : 0.0, ""});
            } else {
                bool res = false;
                if (left.is_numeric && right.is_numeric) {
                    if (op == "=" || op == "==") {
                        res = (std::abs(left.num_val - right.num_val) < 1e-9);
                    } else if (op == "!=" || op == "<>") {
                        res = (std::abs(left.num_val - right.num_val) >= 1e-9);
                    } else if (op == "<") {
                        res = (left.num_val < right.num_val);
                    } else if (op == ">") {
                        res = (left.num_val > right.num_val);
                    } else if (op == "<=") {
                        res = (left.num_val <= right.num_val);
                    } else if (op == ">=") {
                        res = (left.num_val >= right.num_val);
                    }
                } else {
                    if (op == "=" || op == "==") {
                        res = (left.str_val == right.str_val);
                    } else if (op == "!=" || op == "<>") {
                        res = (left.str_val != right.str_val);
                    } else if (op == "<") {
                        res = (left.str_val < right.str_val);
                    } else if (op == ">") {
                        res = (left.str_val > right.str_val);
                    } else if (op == "<=") {
                        res = (left.str_val <= right.str_val);
                    } else if (op == ">=") {
                        res = (left.str_val >= right.str_val);
                    }
                }
                st.push({true, res ? 1.0 : 0.0, ""});
            }
        }
    }

    if (st.empty()) {
        return false;
    }
    return st.top().num_val != 0.0;
}

bool RPNEvaluator::EvaluateExpression(const std::string& expr, const Row& row, const Table& table) {
    if (expr.empty()) {
        return true;
    }
    auto tokens = Tokenize(expr);
    auto rpn = ToRPN(tokens);
    return Evaluate(rpn, row, table);
}
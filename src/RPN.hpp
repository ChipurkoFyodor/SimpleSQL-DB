#pragma once
#include "Table.hpp"
#include <string>
#include <vector>

/**
 * @brief Тип лексемы в выражении WHERE.
 */
enum class RPNTokenType {
    NUMBER,
    STRING,
    IDENTIFIER,
    OPERATOR,
    LPAREN,
    RPAREN
};

/**
 * @brief Лексема для алгоритма обратной польской записи (ОПЗ).
 */
struct RPNToken {
    RPNTokenType type;
    std::string text;
};

/**
 * @brief Вычислитель условий WHERE на базе Обратной Польской Записи (ОПЗ).
 */
class RPNEvaluator {
public:
    /**
     * @brief Разбивает строку условия WHERE на токены.
     */
    static std::vector<RPNToken> Tokenize(const std::string& expr);

    /**
     * @brief Переводит инфиксную запись токенов в Обратную Польскую Запись (алгоритм сортировочной станции).
     */
    static std::vector<RPNToken> ToRPN(const std::vector<RPNToken>& tokens);

    /**
     * @brief Вычисляет значение ОПЗ-выражения для конкретной строки таблицы.
     */
    static bool Evaluate(const std::vector<RPNToken>& rpn, const Row& row, const Table& table);

    /**
     * @brief Удобный метод полного цикла: парсинг и вычисление выражения WHERE.
     */
    static bool EvaluateExpression(const std::string& expr, const Row& row, const Table& table);
};
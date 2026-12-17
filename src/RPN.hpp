#ifndef RPN_HPP_SRC
#define RPN_HPP_SRC

#include "Table.hpp"
#include <string>
#include <vector>

/**
 * @brief Тип лексемы в выражении WHERE.
 */
enum class RPNTokenType : uint8_t {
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
    [[nodiscard]] static std::vector<RPNToken> Tokenize(const std::string& expr);

    /**
     * @brief Переводит инфиксную запись токенов в Обратную Польскую Запись (алгоритм сортировочной станции).
     */
    [[nodiscard]] static std::vector<RPNToken> ToRPN(const std::vector<RPNToken>& tokens);

    /**
     * @brief Вычисляет значение ОПЗ-выражения для конкретной строки таблицы.
     */
    [[nodiscard]] static bool Evaluate(const std::vector<RPNToken>& rpn, const Row& row, const Table& table);

    /**
     * @brief Удобный метод полного цикла: парсинг и вычисление выражения WHERE.
     */
    [[nodiscard]] static bool EvaluateExpression(const std::string& expr, const Row& row, const Table& table);
};

#endif
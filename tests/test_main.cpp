#include <gtest/gtest.h>
#include "MyList.hpp"
#include "DatabaseEngine.hpp"
#include "SQLCommand.hpp"
#include "RPN.hpp"
#include <cstdio>

// 1. Тестирование кастомного двусвязного списка MyList<T>
TEST(MyListTest, PushPopAndAccess) {
    MyList<int> list;
    EXPECT_TRUE(list.Empty());
    EXPECT_EQ(list.Size(), 0u);

    list.PushBack(10);
    list.PushBack(20);
    list.PushFront(5);

    EXPECT_FALSE(list.Empty());
    EXPECT_EQ(list.Size(), 3u);
    EXPECT_EQ(list.Get(0), 5);
    EXPECT_EQ(list.Get(1), 10);
    EXPECT_EQ(list.Get(2), 20);

    list.PopFront();
    EXPECT_EQ(list.Get(0), 10);
    list.PopBack();
    EXPECT_EQ(list.Size(), 1u);
    EXPECT_EQ(list.Get(0), 10);
}

TEST(MyListTest, FindRemoveAndRemoveAt) {
    MyList<std::string> list;
    list.PushBack("CREATE");
    list.PushBack("INSERT");
    list.PushBack("SELECT");
    list.PushBack("DELETE");

    EXPECT_EQ(*std::find(list.Begin(), list.End(), "SELECT"), "SELECT");
    EXPECT_EQ(std::find(list.Begin(), list.End(), "UPDATE"), list.End());

    list.Erase(std::find(list.Begin(), list.End(), "INSERT"));
    EXPECT_EQ(list.Size(), 3u);
    EXPECT_EQ(list.Get(1), "SELECT");

    list.RemoveAt(1);
    EXPECT_EQ(list.Size(), 2u);
    EXPECT_EQ(list.Get(1), "DELETE");
}

// 2. Тестирование парсера SQL, ОПЗ (WHERE) и агрегатных функций
TEST(SQLAndRPNTest, CreateInsertSelectWhereOrderAndAggregates) {
    auto& db = DatabaseEngine::GetInstance();
    db.Reset();

    db.ExecuteSQL("CREATE TABLE employees (id INT UNIQUE, name TEXT, salary INT, dept TEXT);");
    db.ExecuteSQL("INSERT INTO employees VALUES (1, 'Alice', 1200, 'IT');");
    db.ExecuteSQL("INSERT INTO employees VALUES (2, 'Bob', 800, 'HR');");
    db.ExecuteSQL("INSERT INTO employees VALUES (3, 'Charlie', 1500, 'IT');");

    // Проверка ОПЗ с арифметикой и логикой: (salary + 200 > 1300) AND dept = 'IT'
    std::string res = db.ExecuteSQL("SELECT name, salary FROM employees WHERE (salary + 200 > 1300) AND dept = 'IT' ORDER BY salary DESC;");
    EXPECT_NE(res.find("Charlie"), std::string::npos);
    EXPECT_NE(res.find("Alice"), std::string::npos);
    EXPECT_EQ(res.find("Bob"), std::string::npos);
    EXPECT_LT(res.find("Charlie"), res.find("Alice")); // Проверка DESC сортировки

    // Проверка агрегатных функций COUNT, SUM, AVG, MIN, MAX
    std::string agg = db.ExecuteSQL("SELECT COUNT(*), SUM(salary), AVG(salary), MIN(salary), MAX(salary) FROM employees;");
    EXPECT_NE(agg.find("COUNT(*) = 3"), std::string::npos);
    EXPECT_NE(agg.find("SUM(salary) = 3500"), std::string::npos);
    EXPECT_NE(agg.find("MIN(salary) = 800"), std::string::npos);
    EXPECT_NE(agg.find("MAX(salary) = 1500"), std::string::npos);
}
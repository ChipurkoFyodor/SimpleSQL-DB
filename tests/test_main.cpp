#include <gtest/gtest.h>
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include "DatabaseEngine.hpp"
#include "Menu.hpp"
#include "MyList.hpp"
#include "RPN.hpp"
#include "SQLCommand.hpp"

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
    EXPECT_EQ(list.Front(), 5);
    EXPECT_EQ(list.Back(), 20);
    EXPECT_EQ(list.Get(0), 5);
    EXPECT_EQ(list.Get(1), 10);
    EXPECT_EQ(list.Get(2), 20);

    list.PopFront();
    EXPECT_EQ(list.Get(0), 10);
    list.PopBack();
    EXPECT_EQ(list.Size(), 1u);
    EXPECT_EQ(list.Get(0), 10);
}

TEST(MyListTest, FindContainsRemoveAndConstIterators) {
    MyList<std::string> list;
    list.PushBack("CREATE");
    list.PushBack("INSERT");
    list.PushBack("SELECT");
    list.PushBack("DELETE");

    // Собственные Find и Contains
    EXPECT_TRUE(list.Contains("SELECT"));
    EXPECT_FALSE(list.Contains("UPDATE"));

    auto it = list.Find("SELECT");
    ASSERT_NE(it, list.End());
    EXPECT_EQ(*it, "SELECT");
    EXPECT_EQ(list.Find("UPDATE"), list.End());

    // Константный итератор и range-based for
    const MyList<std::string>& const_ref = list;
    auto cit = const_ref.Find("CREATE");
    ASSERT_NE(cit, const_ref.Cend());
    EXPECT_EQ(*cit, "CREATE");

    size_t count = 0;
    for (const auto& item : const_ref) {
        EXPECT_FALSE(item.empty());
        ++count;
    }
    EXPECT_EQ(count, 4u);

    // Удаление по значению и индексу
    EXPECT_TRUE(list.Remove("INSERT"));
    EXPECT_FALSE(list.Remove("NON_EXISTENT"));
    EXPECT_EQ(list.Size(), 3u);
    EXPECT_EQ(list.Get(1), "SELECT");

    list.RemoveAt(1);
    EXPECT_EQ(list.Size(), 2u);
    EXPECT_EQ(list.Get(1), "DELETE");
}

TEST(MyListTest, CopyMoveAndErrorHandling) {
    MyList<int> empty_list;
    EXPECT_THROW(empty_list.PopBack(), std::out_of_range);
    EXPECT_THROW(empty_list.PopFront(), std::out_of_range);
    EXPECT_THROW((void)empty_list.Front(), std::out_of_range);
    EXPECT_THROW((void)empty_list.Back(), std::out_of_range);
    EXPECT_THROW((void)empty_list.Get(0), std::out_of_range);
    EXPECT_THROW(empty_list.RemoveAt(0), std::out_of_range);
    EXPECT_THROW(empty_list.Erase(empty_list.End()), std::invalid_argument);

    MyList<int> orig;
    orig.PushBack(1);
    orig.PushBack(2);

    MyList<int> copied(orig);
    EXPECT_EQ(copied.Size(), 2u);
    EXPECT_EQ(copied.Get(1), 2);

    MyList<int> moved(std::move(copied));
    EXPECT_EQ(moved.Size(), 2u);
    EXPECT_TRUE(copied.Empty());
}

// 2. Тестирование парсера SQL, ОПЗ (WHERE), UPDATE/DELETE и агрегатных функций
TEST(SQLAndRPNTest, CreateInsertSelectWhereOrderAndAggregates) {
    auto& db = DatabaseEngine::GetInstance();
    db.Reset();

    db.ExecuteSQL("CREATE TABLE employees (id INT UNIQUE, name TEXT, salary INT, dept TEXT);");
    db.ExecuteSQL("INSERT INTO employees VALUES (1, 'Alice', 1200, 'IT');");
    db.ExecuteSQL("INSERT INTO employees VALUES (2, 'Bob', 800, 'HR');");
    db.ExecuteSQL("INSERT INTO employees VALUES (3, 'Charlie', 1500, 'IT');");

    // Проверка ОПЗ с арифметикой и логикой: (salary + 200 > 1300) AND dept = 'IT'
    std::string res = db.ExecuteSQL(
        "SELECT name, salary FROM employees WHERE (salary + 200 > 1300) AND dept = 'IT' ORDER BY salary DESC;");
    EXPECT_NE(res.find("Charlie"), std::string::npos);
    EXPECT_NE(res.find("Alice"), std::string::npos);
    EXPECT_EQ(res.find("Bob"), std::string::npos);
    EXPECT_LT(res.find("Charlie"), res.find("Alice"));

    // Проверка агрегатных функций COUNT, SUM, AVG, MIN, MAX
    std::string agg = db.ExecuteSQL(
        "SELECT COUNT(*), SUM(salary), AVG(salary), MIN(salary), MAX(salary) FROM employees;");
    EXPECT_NE(agg.find("COUNT(*) = 3"), std::string::npos);
    EXPECT_NE(agg.find("SUM(salary) = 3500"), std::string::npos);
    EXPECT_NE(agg.find("MIN(salary) = 800"), std::string::npos);
    EXPECT_NE(agg.find("MAX(salary) = 1500"), std::string::npos);
}

TEST(SQLAndRPNTest, UpdateDeleteAndBlobField) {
    auto& db = DatabaseEngine::GetInstance();
    db.Reset();

    db.ExecuteSQL("CREATE TABLE files (id INT UNIQUE, meta BLOB, size INT);");
    db.ExecuteSQL("INSERT INTO files VALUES (1, 'avatar.png', 512);");
    db.ExecuteSQL("INSERT INTO files VALUES (2, 'doc.pdf', 2048);");

    std::string upd = db.ExecuteSQL("UPDATE files SET size = 1024 WHERE id = 1;");
    EXPECT_NE(upd.find("1 row(s) updated"), std::string::npos);

    std::string sel = db.ExecuteSQL("SELECT * FROM files WHERE NOT (size > 1500);");
    EXPECT_NE(sel.find("avatar.png"), std::string::npos);
    EXPECT_EQ(sel.find("doc.pdf"), std::string::npos);

    std::string del = db.ExecuteSQL("DELETE FROM files WHERE id = 2;");
    EXPECT_NE(del.find("1 row(s) deleted"), std::string::npos);
    EXPECT_EQ(db.GetTable("files").GetRowCount(), 1u);
}

TEST(SQLAndRPNTest, ErrorHandlingAndConstraints) {
    auto& db = DatabaseEngine::GetInstance();
    db.Reset();

    db.ExecuteSQL("CREATE TABLE users (id INT UNIQUE, name TEXT);");
    db.ExecuteSQL("INSERT INTO users VALUES (1, 'Alice');");
    db.ExecuteSQL("INSERT INTO users VALUES (2, 'Bob');");

    // Ошибки парсера
    EXPECT_THROW(db.ExecuteSQL(""), std::invalid_argument);
    EXPECT_THROW(db.ExecuteSQL("UNKNOWN COMMAND foo;"), std::invalid_argument);
    EXPECT_THROW(db.ExecuteSQL("SELECT * users;"), std::invalid_argument);

    // Ошибки типов, UNIQUE и схемы
    EXPECT_THROW(db.ExecuteSQL("INSERT INTO users VALUES ('not_int', 'Eve');"), std::invalid_argument);
    EXPECT_THROW(db.ExecuteSQL("INSERT INTO users VALUES (1, 'Duplicate');"), std::runtime_error);
    EXPECT_THROW(db.ExecuteSQL("UPDATE users SET id = 1 WHERE id = 2;"), std::runtime_error);
    EXPECT_THROW(db.ExecuteSQL("SELECT * FROM missing_table;"), std::runtime_error);
    EXPECT_THROW(db.ExecuteSQL("SELECT missing_col FROM users;"), std::runtime_error);

    // Ошибки в ОПЗ (WHERE)
    EXPECT_THROW(db.ExecuteSQL("SELECT * FROM users WHERE (id = 1;"), std::runtime_error);
    EXPECT_THROW(db.ExecuteSQL("SELECT * FROM users WHERE 10 / 0 = 1;"), std::runtime_error);
    EXPECT_THROW(db.ExecuteSQL("SELECT * FROM users WHERE bad_col = 1;"), std::runtime_error);
}

// 3. Тестирование сериализации (CSV, Бинарный дамп), скриптов и отката (Undo)
TEST(PersistenceAndUndoTest, BinaryAndCSVSerializationScriptAndUndo) {
    auto& db = DatabaseEngine::GetInstance();
    db.Reset();

    db.ExecuteSQL("CREATE TABLE products (id INT UNIQUE, title TEXT, price INT);");
    db.ExecuteSQL("INSERT INTO products VALUES (10, 'Laptop', 1000);");
    db.ExecuteSQL("INSERT INTO products VALUES (20, 'Mouse', 50);");

    // Экспорт и импорт CSV
    const std::string csv_file = "test_products.csv";
    db.ExportTableCSV("products", csv_file);
    db.ExecuteSQL("DROP TABLE products;");
    EXPECT_EQ(db.ListTables().size(), 0u);

    db.ImportTableCSV("products", csv_file);
    EXPECT_EQ(db.GetTable("products").GetRowCount(), 2u);
    std::remove(csv_file.c_str());

    // Проверка Undo через MyList
    db.ExecuteSQL("DELETE FROM products WHERE id = 20;");
    EXPECT_EQ(db.GetTable("products").GetRowCount(), 1u);
    EXPECT_TRUE(db.UndoLastOperation());
    EXPECT_EQ(db.GetTable("products").GetRowCount(), 2u);

    // Откат до конца
    while (db.UndoLastOperation()) {}
    EXPECT_FALSE(db.UndoLastOperation());

    // Пакетный .sql скрипт
    const std::string script_file = "test_script.sql";
    {
        std::ofstream out(script_file);
        out << "-- Comment line\n"
            << "CREATE TABLE logs (id INT UNIQUE, msg TEXT);\n"
            << "INSERT INTO logs VALUES (1, 'boot');\n";
    }
    EXPECT_NO_THROW(db.ExecuteScript(script_file));
    EXPECT_EQ(db.GetTable("logs").GetRowCount(), 1u);
    std::remove(script_file.c_str());
    EXPECT_THROW(db.ExecuteScript("missing_script_123.sql"), std::runtime_error);

    // Сохранение и загрузка бинарного дампа .bin_db
    const std::string bin_file = "test_dump.bin_db";
    db.SaveBinaryDump(bin_file);

    db.Reset();
    EXPECT_EQ(db.ListTables().size(), 0u);

    db.LoadBinaryDump(bin_file);
    ASSERT_EQ(db.ListTables().size(), 1u);
    EXPECT_EQ(db.GetTable("logs").GetRowCount(), 1u);
    std::remove(bin_file.c_str());

    // Повреждённый бинарный файл
    const std::string bad_bin = "bad_dump.bin_db";
    {
        std::ofstream out(bad_bin, std::ios::binary);
        out << "NOT_SSQL_DATA";
    }
    EXPECT_THROW(db.LoadBinaryDump(bad_bin), std::runtime_error);
    std::remove(bad_bin.c_str());
}

// 4. Тестирование разграничения прав доступа (RBAC: ReadOnlyUser vs AdminUser)
TEST(RBACTest, ReadOnlyUserCannotModifyDataAndPasswordPreserved) {
    auto& db = DatabaseEngine::GetInstance();
    db.Reset();

    db.ExecuteSQL("CREATE TABLE secrets (id INT UNIQUE, info TEXT);");
    db.ExecuteSQL("INSERT INTO secrets VALUES (1, 'TopSecret');");

    // Создаём пользователя с кастомным паролем и проверяем смену роли без сброса пароля
    db.AddUser("alice", "my_secret_pw", false);
    ASSERT_TRUE(db.Login("alice", "my_secret_pw"));
    EXPECT_EQ(db.GetCurrentUser()->GetRole(), "READ_ONLY");

    // Чтение (SELECT) разрешено
    EXPECT_NO_THROW({
        std::string res = db.ExecuteSQL("SELECT * FROM secrets;");
        EXPECT_NE(res.find("TopSecret"), std::string::npos);
    });

    // Модификация и администрирование запрещены
    EXPECT_THROW(db.ExecuteSQL("INSERT INTO secrets VALUES (2, 'Hack');"), std::runtime_error);
    EXPECT_THROW(db.ExecuteSQL("UPDATE secrets SET info = 'None' WHERE id = 1;"), std::runtime_error);
    EXPECT_THROW(db.ExecuteSQL("DELETE FROM secrets WHERE id = 1;"), std::runtime_error);
    EXPECT_THROW(db.ExecuteSQL("DROP TABLE secrets;"), std::runtime_error);
    EXPECT_THROW(db.UndoLastOperation(), std::runtime_error);
    EXPECT_THROW(db.AddUser("bob", "123", false), std::runtime_error);

    // Админ повышает права alice — её пароль должен остаться 'my_secret_pw'
    ASSERT_TRUE(db.Login("admin", "1234"));
    db.ChangeUserRole("alice", true);
    ASSERT_TRUE(db.Login("alice", "my_secret_pw"));
    EXPECT_EQ(db.GetCurrentUser()->GetRole(), "ADMIN");
}

// 5. Тестирование парсинга и валидации аргументов CLI
TEST(CLITest, ParseAndValidateArgs) {
    char arg0[] = "db_app";
    char arg1[] = "--user=admin";
    char arg2[] = "--password=1234";
    char arg3[] = "--log-level=debug";
    char arg4[] = "--execute=SELECT * FROM t;";
    char* argv_ok[] = {arg0, arg1, arg2, arg3, arg4};

    CLIConfig cfg = Menu::ParseArgs(5, argv_ok);
    EXPECT_EQ(cfg.username, "admin");
    EXPECT_EQ(cfg.password, "1234");
    EXPECT_EQ(cfg.log_level, "debug");
    EXPECT_TRUE(cfg.log_console);
    EXPECT_EQ(cfg.execute_query, "SELECT * FROM t;");

    // Неизвестный флаг и неверный уровень логирования должны отклоняться
    char bad_flag[] = "--unknown-option";
    char* argv_bad1[] = {arg0, bad_flag};
    EXPECT_THROW((void)Menu::ParseArgs(2, argv_bad1), std::invalid_argument);

    char bad_lvl[] = "--log-level=VERBOSE";
    char* argv_bad2[] = {arg0, bad_lvl};
    EXPECT_THROW((void)Menu::ParseArgs(2, argv_bad2), std::invalid_argument);

    char empty_file[] = "--file=";
    char* argv_bad3[] = {arg0, empty_file};
    EXPECT_THROW((void)Menu::ParseArgs(2, argv_bad3), std::invalid_argument);
}
# SimpleSQL-DB

Компактная консольная реляционная СУБД на **C++20** с поддержкой подмножества SQL, вычислением выражений `WHERE` через обратную польскую запись (ОПЗ), ролевой моделью доступа (RBAC), бинарной и CSV-сериализацией, транзакционным журналом с поддержкой `Undo` и покрытием тестами на GoogleTest.

---

## Быстрый старт: сборка и запуск

### Зависимости
Ручная установка библиотек не требуется — **CMake** автоматически загружает их через `FetchContent` при первой конфигурации:
* **`spdlog` (`v1.12.0`)** — журналирование событий и ошибок;
* **`GoogleTest` (`v1.14.0`)** — модульное тестирование.

### Сборка через CMake

#### Linux / macOS / WSL
```bash
# 1. Конфигурация проекта
cmake -B build -DCMAKE_BUILD_TYPE=Release

# 2. Сборка приложения (db_app) и тестов (db_tests)
cmake --build build -j

# 3. Запуск модульных тестов
ctest --test-dir build --output-on-failure
# Или напрямую:
./build/tests/db_tests

# 4. Запуск интерактивной консоли
./build/src/db_app
```

#### Windows (MSVC / MinGW)
```powershell
# 1. Конфигурация и сборка
cmake -B build
cmake --build build --config Release

# 2. Запуск тестов
ctest --test-dir build -C Release --output-on-failure

# 3. Запуск приложения
.\build\src\Release\db_app.exe
```

### Учётные записи по умолчанию
При инициализации базы создаются две учётные записи:
* **`admin`** / пароль **`1234`** — роль `ADMIN` (полный доступ: чтение, запись, DDL, управление пользователями, откат `Undo`);
* **`guest`** / пароль **`guest`** — роль `READ_ONLY` (только запросы на чтение `SELECT` и просмотр схем).

---

## Структура проекта

```text
SimpleSQL-DB/
├── CMakeLists.txt             # Корневая конфигурация CMake (C++20, FetchContent)
├── README.md                  # Документация проекта
├── src/
│   ├── CMakeLists.txt         # Сборка библиотеки ядра simplesql_core и бинарника db_app
│   ├── main.cpp               # Точка входа
│   ├── MyList.hpp             # Шаблонный кольцевой двусвязный список (sentinel + итераторы)
│   ├── Logger.hpp             # Обёртка над spdlog с валидацией уровней логирования
│   ├── Field.hpp / .cpp       # Иерархия типов данных (Field, IntegerField, StringField, BlobField)
│   ├── User.hpp / .cpp        # Ролевая модель доступа (User, ReadOnlyUser, AdminUser)
│   ├── Table.hpp / .cpp       # Таблица, столбцы, UNIQUE-ключи, CSV и бинарная сериализация
│   ├── RPN.hpp / .cpp         # Токенизатор и стековый вычислитель WHERE через ОПЗ
│   ├── SQLCommand.hpp / .cpp  # Паттерн Command (DDL/DML команды, парсер SQL, агрегатные функции)
│   ├── DatabaseEngine.hpp / .cpp # Ядро СУБД, управление таблицами/правами и журнал Undo
│   └── Menu.hpp / .cpp        # Консольное меню и парсер/валидатор CLI-аргументов
└── tests/
    ├── CMakeLists.txt         # Сборка тестового таргета db_tests
    └── test_main.cpp          # Юнит-тесты GoogleTest (позитивные и негативные сценарии)
```

---

## Архитектура и ключевые компоненты

### Объектная модель и паттерны
* **Иерархия типов (`Field`):** полиморфные типы `IntegerField`, `StringField` и `BlobField` (`std::vector<uint8_t>`) с поддержкой сравнения, клонирования и бинарной сериализации.
* **Команды (`SQLCommand`):** паттерн Command — базовый интерфейс с `Execute()` и `IsMutating()`, разделённый на `DDLCommand` (`CreateTableCommand`, `DropTableCommand`) и `DMLCommand` (`InsertCommand`, `SelectCommand`, `UpdateCommand`, `DeleteCommand`).
* **Контроль доступа (`User`):** `ReadOnlyUser` и `AdminUser` с проверкой прав до исполнения модифицирующих запросов и полиморфной сменой роли через `WithRole()` без потери пароля.
* **История операций и откат (`TransactionRecord` / `MyList<T>`):** перед выполнением мутирующих запросов сохраняется снимок состояния таблиц (`Memento`), что позволяет откатывать изменения (`Undo`).

### Собственный контейнер `MyList<T>`
Для хранения журнала транзакций реализован шаблонный кольцевой двусвязный список с фиктивным узлом (`sentinel_`):
* разделение базовой структуры связей (`Direction`) и узла с данными (`MyListNode`), что позволяет хранить типы без конструктора по умолчанию;
* полная поддержка **Правила пяти** (копирование, `noexcept`-перемещение и `Swap` со строгой гарантией исключений в `operator=`);
* двунаправленные `Iterator` и `ConstIterator`, совместимость со стандартным `range-based for`;
* методы: `PushBack` / `PushFront` (копирование и перемещение), `PopBack` / `PopFront`, `Erase`, `Remove`, `RemoveAt`, `Find`, `Contains`, `Get`, `Front`, `Back`, `Empty`, `Size`, `Clear`.

### Вычислитель `WHERE` (ОПЗ)
`RPNEvaluator` разбивает выражение на лексемы, переводит их в обратную польскую запись алгоритмом сортировочной станции Дейкстры и вычисляет предикат на стеке. Поддерживаются:
* логические операторы: `AND`, `OR`, `NOT`;
* сравнения: `=`, `==`, `!=`, `<>`, `<`, `>`, `<=`, `>=`;
* арифметика: `+`, `-`, `*`, `/` (с проверкой деления на ноль) и произвольная вложенность скобок.

---

## Поддерживаемый SQL и форматы данных

* **DDL:** `CREATE TABLE <name> (col1 TYPE [UNIQUE], ...)`, `DROP TABLE <name>` (типы: `INT`/`INTEGER`, `TEXT`/`STRING`/`VARCHAR`, `BLOB`).
* **DML:** `INSERT INTO`, `SELECT <cols|*> ... [WHERE <expr>] [ORDER BY <col> [ASC|DESC]]`, `UPDATE ... SET ... [WHERE <expr>]`, `DELETE FROM ... [WHERE <expr>]`.
* **Агрегатные функции:** `COUNT`, `SUM`, `AVG`, `MIN`, `MAX`.
* **Экспорт / импорт:** текстовый CSV (с заголовком схемы `col:TYPE`), бинарные дампы `.bin_db` (сигнатура `SSQL` и полиморфная сериализация полей) и пакетное исполнение `.sql`-скриптов с поддержкой комментариев `--`.

### Примеры SQL-запросов
```sql
CREATE TABLE employees (id INT UNIQUE, name TEXT, salary INT, dept TEXT);
INSERT INTO employees VALUES (1, 'Alice', 1200, 'IT');
INSERT INTO employees VALUES (2, 'Bob', 800, 'HR');
INSERT INTO employees VALUES (3, 'Charlie', 1500, 'IT');

-- Фильтрация через ОПЗ и сортировка
SELECT name, salary FROM employees
WHERE (salary + 200 > 1300) AND dept = 'IT'
ORDER BY salary DESC;

-- Агрегатные функции
SELECT COUNT(*), SUM(salary), AVG(salary), MIN(salary), MAX(salary) FROM employees;

-- Обновление и удаление
UPDATE employees SET salary = 1600 WHERE name = 'Charlie';
DELETE FROM employees WHERE dept = 'HR';
```

---

## Режимы работы и CLI

Приложение работает как в **интерактивном режиме** (двухуровневое консольное меню + SQL-консоль до `EXIT`/`QUIT`/`BACK`), так и в **пакетном режиме** через аргументы командной строки:

* `--help`, `-h` — справка по флагам;
* `--file=<path>` — загрузка бинарного дампа `.bin_db` при старте;
* `--execute="<SQL>"` — выполнение одиночного SQL-запроса без входа в меню;
* `--script=<path.sql>` — пакетное выполнение SQL-скрипта;
* `--log-level=<LEVEL>` — уровень логирования (`DEBUG`, `INFO`, `WARNING`, `ERROR`);
* `--log-console` — дублирование логов в консоль (помимо `database.log`);
* `--user=<login> --password=<pass>` — авторизация при запуске.

### Примеры запуска
```bash
# Выполнение одного запроса с отладочными логами
./build/src/db_app --user=admin --password=1234 --log-level=DEBUG \
  --execute="CREATE TABLE users (id INT UNIQUE, name TEXT);"

# Загрузка дампа и запрос под пользователем READ_ONLY
./build/src/db_app --file=mydb.bin_db --user=guest --password=guest \
  --execute="SELECT * FROM users;"

# Выполнение SQL-скрипта с выводом логов в консоль
./build/src/db_app --script=queries.sql --log-level=INFO --log-console
```

---

## Тестирование и качество кода

* **GoogleTest (`tests/test_main.cpp`):**
  * `MyListTest` — операции вставки/удаления, поиск, константные итераторы, копирование/перемещение и обработка граничных ошибок;
  * `SQLAndRPNTest` — DDL/DML, ОПЗ, `ORDER BY`, агрегатные функции, `BLOB`, ошибки парсера, ограничения типов/`UNIQUE` и некорректные выражения;
  * `PersistenceAndUndoTest` — CSV, бинарные дампы `.bin_db`, повреждённые файлы, `.sql`-скрипты и механизм `Undo`;
  * `RBACTest` — разграничение прав `ReadOnlyUser` / `AdminUser` и сохранение пароля при смене роли;
  * `CLITest` — разбор и валидация флагов командной строки.
* **Логирование (`spdlog`):** запись событий, предупреждений безопасности и ошибок в `database.log` и опционально в `stdout`.
* **Документирование и стиль:** Doxygen-комментарии публичных интерфейсов, форматирование по `clang-format`.
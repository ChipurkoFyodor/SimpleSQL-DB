#include "Database.hpp"
#include "DatabaseEngine.hpp"
#include "Menu.hpp"

int main(int argc, char* argv[]) {
    DatabaseEngine engine;
    Database db;
    Menu menu(&engine, &db);
    return menu.RunApplication(argc, argv);
}
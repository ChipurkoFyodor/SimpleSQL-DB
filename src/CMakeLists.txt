set(CORE_SOURCES
    Field.cpp
    User.cpp
    Table.cpp
    RPN.cpp
    SQLCommand.cpp
    Database.cpp
    DatabaseEngine.cpp
    Menu.cpp
)

set(CORE_HEADERS
    MyList.hpp
    Logger.hpp
    Field.hpp
    User.hpp
    Table.hpp
    RPN.hpp
    SQLCommand.hpp
    Database.hpp
    DatabaseEngine.hpp
    Menu.hpp
    BinaryIO.hpp
)

add_library(simplesql_core STATIC ${CORE_SOURCES} ${CORE_HEADERS})
target_include_directories(simplesql_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(simplesql_core PUBLIC spdlog::spdlog)

add_executable(db_app main.cpp)
target_link_libraries(db_app PRIVATE simplesql_core)
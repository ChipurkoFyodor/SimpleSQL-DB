add_executable(db_tests test_main.cpp)
target_link_libraries(db_tests PRIVATE simplesql_core GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(db_tests)
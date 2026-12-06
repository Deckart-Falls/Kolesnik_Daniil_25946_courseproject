cmake_minimum_required(VERSION 3.21)

project(CafeOrders VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets Sql)
qt_standard_project_setup()

qt_add_executable(cafe-orders
    src/main.cpp
    src/ui/MainWindow.cpp
    src/ui/MainWindow.h
    src/core/menuitem.h src/core/menuitem.cpp
    src/core/dish.h src/core/dish.cpp
    src/core/drink.h src/core/drink.cpp
    src/core/menu.h src/core/menu.cpp

)

target_link_libraries(cafe-orders PRIVATE Qt6::Widgets Qt6::Sql)

set_target_properties(cafe-orders PROPERTIES WIN32_EXECUTABLE TRUE)

if(MSVC)
    target_compile_options(cafe-orders PRIVATE /W4 /utf-8)
else()
    target_compile_options(cafe-orders PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(core-check
    tests/core_check.cpp
    src/core/menuitem.cpp
    src/core/menuitem.h
    src/core/dish.h
    src/core/dish.cpp
    src/core/drink.h
    src/core/drink.cpp
)

target_include_directories(core-check PRIVATE src/core)

add_executable(sqlite-check tests/sqlite_check.cpp)
target_link_libraries(sqlite-check PRIVATE Qt6::Sql)

add_executable(menu-check
    tests/menu_check.cpp
    src/core/menu.h src/core/menu.cpp
    src/core/menuitem.h src/core/menuitem.cpp
    src/core/dish.h src/core/dish.cpp
    src/core/drink.h src/core/drink.cpp
)
target_include_directories(menu-check PRIVATE src/core)

enable_testing()
add_test(NAME core-check COMMAND core-check)
add_test(NAME sqlite-check COMMAND sqlite-check)
add_test(NAME menu-check COMMAND menu-check)

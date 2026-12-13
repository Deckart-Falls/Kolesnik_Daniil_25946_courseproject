cmake_minimum_required(VERSION 3.21)
project(CafeOrders VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets Sql)
qt_standard_project_setup()
qt_add_resources(DATABASE_RESOURCES data/database.qrc)

set(CAFE_SOURCES
    src/core/menuitem.h src/core/menuitem.cpp
    src/core/dish.h src/core/dish.cpp
    src/core/drink.h src/core/drink.cpp
    src/core/menu.h src/core/menu.cpp
    src/core/orderitem.h src/core/orderitem.cpp
    src/core/order.h src/core/order.cpp
    src/core/orderstatus.h src/core/discount.h
    src/core/percentagediscount.h src/core/percentagediscount.cpp
    src/core/fixeddiscount.h src/core/fixeddiscount.cpp
    src/core/receipt.h src/core/receipt.cpp
    src/core/cafeservice.h src/core/cafeservice.cpp
    src/storage/databasestorage.h src/storage/databasestorage.cpp
    src/ui/MainWindow.h src/ui/MainWindow.cpp
    ${DATABASE_RESOURCES}
)

include(CTest)
option(CAFE_ENABLE_COVERAGE "Measure GCC/gcov coverage in a Debug build" OFF)
if(CAFE_ENABLE_COVERAGE)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU"
       OR NOT CMAKE_BUILD_TYPE STREQUAL "Debug" OR NOT BUILD_TESTING)
        message(FATAL_ERROR "Coverage requires GCC, Debug and BUILD_TESTING=ON")
    endif()
endif()

function(configure_cafe_target target)
    target_include_directories(${target} PRIVATE src/core src/storage src/ui)
    target_link_libraries(${target} PRIVATE Qt6::Widgets Qt6::Sql)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /utf-8)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    if(CAFE_ENABLE_COVERAGE)
        target_compile_options(${target} PRIVATE --coverage -O0 -g -fprofile-abs-path)
        target_link_options(${target} PRIVATE --coverage)
    endif()
endfunction()

# Запуск обычной программы
qt_add_executable(cafe-orders src/main.cpp ${CAFE_SOURCES})
configure_cafe_target(cafe-orders)
set_target_properties(cafe-orders PROPERTIES WIN32_EXECUTABLE TRUE)

# Запуск тестов
if(BUILD_TESTING)
    include(FetchContent)
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    if(POLICY CMP0135)
        cmake_policy(SET CMP0135 NEW)
    endif()
    FetchContent_Declare(googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.18.0.zip
        URL_HASH SHA256=63b9c77751a5b8f492486005f67533fdc58682b67476fcb91650be5958d5195a
    )
    FetchContent_MakeAvailable(googletest)
    set_target_properties(gtest gtest_main PROPERTIES AUTOMOC OFF AUTOUIC OFF)
    if(MINGW)
        # Этот комплект MinGW требует mingwex после архива GoogleTest.
        target_link_libraries(gtest INTERFACE mingwex)
    endif()

    add_executable(cafe-tests
        tests/qt_widgets_test_main.cpp
        tests/core_check.cpp
        tests/menu_check.cpp
        tests/orderitem_check.cpp
        tests/order_check.cpp
        tests/discount_check.cpp
        tests/order_status_check.cpp
        tests/receipt_check.cpp
        tests/cafeservice_check.cpp
        tests/sqlite_check.cpp
        tests/storage_check.cpp
        tests/gui_check.cpp
        tests/robustness_check.cpp
        ${CAFE_SOURCES}
    )
    configure_cafe_target(cafe-tests)
    target_link_libraries(cafe-tests PRIVATE GTest::gtest)
    # Доступ к повреждённой модели есть только у тестов, но не у cafe-orders.
    target_compile_definitions(cafe-tests PRIVATE CAFE_TEST_ACCESS)

    include(GoogleTest)
    gtest_discover_tests(cafe-tests
        DISCOVERY_MODE PRE_TEST
        DISCOVERY_TIMEOUT 60
        PROPERTIES TIMEOUT 60
    )
endif()

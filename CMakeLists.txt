cmake_minimum_required(VERSION 3.16)
project(ElectricityConsumptionCalculator LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

add_library(ecc_core STATIC
    src/core.cpp
    src/authentication.cpp
)
target_include_directories(ecc_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(ecc_core PUBLIC Threads::Threads ${CMAKE_DL_LIBS})

add_executable(ecc_server
    src/main.cpp
)
target_link_libraries(ecc_server PRIVATE ecc_core Threads::Threads ${CMAKE_DL_LIBS})

enable_testing()
add_executable(ecc_tests
    tests/test.cpp
)
target_link_libraries(ecc_tests PRIVATE ecc_core Threads::Threads ${CMAKE_DL_LIBS})
add_test(NAME ElectricityCalculatorTests COMMAND ecc_tests)

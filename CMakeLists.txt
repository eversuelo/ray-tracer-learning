cmake_minimum_required(VERSION 3.26)
project(rayo VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Opciones globales de compilación (warnings fuertes)
add_compile_options(
    -Wall -Wextra -Wpedantic
    -Wno-unused-parameter
)

# Fetch Catch2 para tests
include(FetchContent)
FetchContent_Declare(
  Catch2
  GIT_REPOSITORY https://github.com/catchorg/Catch2.git
  GIT_TAG        v3.5.2
)
FetchContent_MakeAvailable(Catch2)

# Configurar CLI11
FetchContent_Declare(
  cli11
  GIT_REPOSITORY https://github.com/CLIUtils/CLI11.git
  GIT_TAG        v2.4.1
)
FetchContent_MakeAvailable(cli11)

# Include directories globales
include_directories(src)

# math es header-only
add_library(math INTERFACE)
target_include_directories(math INTERFACE src)

# core
add_library(core src/core/film.cpp)
target_link_libraries(core PUBLIC math)

# Ejecutable rayo
add_executable(rayo src/cli/main.cpp)
target_link_libraries(rayo PRIVATE core CLI11::CLI11)

# Tests unitarios
add_executable(unit_tests
    tests/unit/test_main.cpp
    tests/unit/test_math.cpp
    tests/unit/test_integrator.cpp
)
target_link_libraries(unit_tests PRIVATE Catch2::Catch2WithMain core)

include(CTest)
add_test(NAME unit_tests COMMAND unit_tests)

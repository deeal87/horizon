# Builds and runs the engine-independent test suites:  cmake -S Tests -B Build/Tests && cmake --build Build/Tests && ctest --test-dir Build/Tests
cmake_minimum_required(VERSION 3.20)
project(HorizonTests CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(PERSISTENCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../Source/HorizonPersistence)
add_library(HorizonPersistence STATIC ${PERSISTENCE_DIR}/Private/SaveContainer.cpp)
target_include_directories(HorizonPersistence PUBLIC ${PERSISTENCE_DIR}/Public)
if(MSVC)
  target_compile_options(HorizonPersistence PRIVATE /W4 /WX)
else()
  target_compile_options(HorizonPersistence PRIVATE -Wall -Wextra -Wpedantic -Werror -Wconversion -Wno-sign-conversion)
endif()

add_executable(PersistenceTests Persistence/PersistenceTests.cpp)
target_link_libraries(PersistenceTests PRIVATE HorizonPersistence)

enable_testing()
add_test(NAME Persistence COMMAND PersistenceTests)

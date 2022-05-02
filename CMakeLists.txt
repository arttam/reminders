cmake_minimum_required(VERSION 3.16)
project(reminder)

set (CMAKE_CXX_STANDARD 17)
set (CMAKE_CXX_STANDARD_REQUIRED ON)
set (CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ==== Conan ====
message(STATUS "conan install ${CMAKE_SOURCE_DIR}/conanfile.txt -g cmake ")
execute_process(
   COMMAND conan install ${CMAKE_SOURCE_DIR}/conanfile.txt -g cmake
   OUTPUT_FILE conan_install_output.txt
   ERROR_FILE conan_install_error.txt)

# Conan Paths
if(EXISTS "${CMAKE_BINARY_DIR}/conan_paths.cmake")
   include(${CMAKE_BINARY_DIR}/conan_paths.cmake)
endif()
include(${CMAKE_BINARY_DIR}/conanbuildinfo.cmake)

conan_basic_setup(TARGETS)
# ==== Conan ====

include (${CMAKE_BINARY_DIR}/conanbuildinfo.cmake)
conan_basic_setup()

add_executable (${PROJECT_NAME} src/main.cpp)
target_link_libraries(${PROJECT_NAME} CONAN_PKG::sqlite3)


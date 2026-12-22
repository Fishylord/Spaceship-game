cmake_minimum_required(VERSION 3.28)
project(spaceship CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

# The same static runtime and maths rules for every preset, so a replay does not depend on Windows updates.
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT Embedded)
string(REGEX REPLACE "/W[0-4]|/EH[a-z]+|/GR" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
string(APPEND CMAKE_CXX_FLAGS " /W4 /EHsc /GR /permissive- /Zc:__cplusplus /Zc:preprocessor /utf-8 /fp:precise /bigobj")
set(CMAKE_CXX_FLAGS_RELWITHDEBINFO "/O2 /Ob2")               # preset dev: fast, with asserts
set(CMAKE_CXX_FLAGS_DEBUG "/Od /RTC1")                       # preset debug
set(CMAKE_CXX_FLAGS_RELEASE "/O2 /Ob3 /GL /DNDEBUG")         # preset release
set(CMAKE_EXE_LINKER_FLAGS_RELWITHDEBINFO "/DEBUG:FASTLINK /INCREMENTAL")
set(CMAKE_EXE_LINKER_FLAGS_DEBUG "/DEBUG /INCREMENTAL")
set(CMAKE_EXE_LINKER_FLAGS_RELEASE "/DEBUG /LTCG /OPT:REF /OPT:ICF")
add_compile_definitions(_WIN32_WINNT=0x0A00 UNICODE _UNICODE SSG_PRESET="${SSG_PRESET}")

find_package(nlohmann_json CONFIG REQUIRED)
find_package(EnTT CONFIG REQUIRED)
find_package(enkiTS CONFIG REQUIRED)
find_package(xxHash CONFIG REQUIRED)
find_package(zstd CONFIG REQUIRED)
find_package(unofficial-luau CONFIG REQUIRED)
find_package(Jolt CONFIG REQUIRED)
find_package(doctest CONFIG REQUIRED)

function(ssg_library name)
  file(GLOB sources CONFIGURE_DEPENDS ${name}/*.cpp ${name}/*.h)
  add_library(${name} STATIC ${sources})
  target_include_directories(${name} PUBLIC "${CMAKE_SOURCE_DIR}")
endfunction()

ssg_library(base)
target_link_libraries(base PUBLIC nlohmann_json::nlohmann_json PRIVATE enkiTS::enkiTS xxHash::xxhash zstd::libzstd dbghelp)
target_precompile_headers(base PUBLIC base/base.h)

ssg_library(sim)      # must not use graphics, windows or real time
target_link_libraries(sim PUBLIC base EnTT::EnTT PRIVATE Jolt::Jolt)

ssg_library(access)
target_link_libraries(access PUBLIC sim PRIVATE unofficial::luau::Luau.Compiler unofficial::luau::Luau.VM winmm advapi32)

add_executable(headless headless/main.cpp)
target_link_libraries(headless PRIVATE access)

file(GLOB test_sources CONFIGURE_DEPENDS tests/*.cpp)
add_executable(tests ${test_sources})
target_link_libraries(tests PRIVATE access doctest::doctest Jolt::Jolt)

include(cmake/graphics.cmake)
target_link_libraries(tests PRIVATE engine)
add_dependencies(tests runtime_files)

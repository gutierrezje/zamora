cmake_minimum_required(VERSION 3.25)

project(zamora LANGUAGES C CXX OBJCXX)

if(NOT APPLE)
  message(FATAL_ERROR "zamora is macOS-only")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OBJCXX_STANDARD 23)
set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(ZC_BUILD_SHARED "Build shared library" OFF)
option(ZC_BUILD_NODE "Build Node addon" OFF)
option(ZC_ENABLE_TESTS "Build tests" ON)
option(ZC_ENABLE_WERROR "Treat warnings as errors" ON)
option(ZC_ENABLE_SANITIZERS "Enable sanitizers" OFF)
set(ZC_SANITIZERS "address;undefined" CACHE STRING "Sanitizers to enable")

if(ZC_BUILD_SHARED)
  set(ZC_LIB_TYPE SHARED)
else()
  set(ZC_LIB_TYPE STATIC)
endif()

add_library(zc ${ZC_LIB_TYPE}
  src/core/zc_glyph_extractor.cpp
  src/metal/zc_metal_backend.mm
)

target_include_directories(zc
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_definitions(zc PUBLIC ZC_USE_METAL=1)
if(ZC_BUILD_SHARED)
  target_compile_definitions(zc PUBLIC ZC_SHARED=1)
endif()

function(zc_set_warnings target)
  set(warnings
    -Wall
    -Wextra
    -Wpedantic
    -Wshadow
    -Wconversion
    -Wsign-conversion
    -Wpadded
    -Wfloat-equal
    -Wnon-virtual-dtor
    -Woverloaded-virtual
    -Wnull-dereference
    -Wdouble-promotion
    -Wformat=2
    -Wimplicit-fallthrough
    -Wundef
    -Wcast-align
  )
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    list(APPEND warnings -Wshorten-64-to-32)
  endif()
  if(ZC_ENABLE_WERROR)
    list(APPEND warnings -Werror)
  endif()

  target_compile_options(${target} PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:${warnings}>
    $<$<COMPILE_LANGUAGE:OBJCXX>:${warnings}>
  )
endfunction()

function(zc_enable_sanitizers target)
  if(NOT ZC_ENABLE_SANITIZERS)
    return()
  endif()
  if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "Sanitizers are only wired for Clang")
  endif()
  string(REPLACE ";" "," sanitize_list "${ZC_SANITIZERS}")
  target_compile_options(${target} PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-fsanitize=${sanitize_list} -fno-omit-frame-pointer>
    $<$<COMPILE_LANGUAGE:OBJCXX>:-fsanitize=${sanitize_list} -fno-omit-frame-pointer>
  )
  target_link_options(${target} PRIVATE
    -fsanitize=${sanitize_list}
    -fno-omit-frame-pointer
  )
endfunction()

zc_set_warnings(zc)
zc_enable_sanitizers(zc)

if(APPLE)
  target_link_libraries(zc PUBLIC
    "-framework CoreFoundation"
    "-framework CoreGraphics"
    "-framework CoreText"
    "-framework Metal"
    "-framework QuartzCore"
  )
endif()

if(ZC_BUILD_NODE)
  message(FATAL_ERROR "Node addon is not wired yet (API pending).")
endif()

if(ZC_ENABLE_TESTS)
  include(FetchContent)
  FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG        v3.7.1
    SYSTEM
  )
  FetchContent_MakeAvailable(Catch2)

  enable_testing()

  # Smoke-test demo — kept as a basic sanity check
  add_executable(zc_demo tests/demo.cpp)
  target_link_libraries(zc_demo PRIVATE zc)
  zc_set_warnings(zc_demo)
  zc_enable_sanitizers(zc_demo)
  add_test(NAME zc_demo COMMAND zc_demo)

  # Unit + integration tests
  add_executable(zc_tests
    tests/test_math.cpp
    tests/test_glyph_extractor.cpp
  )
  target_link_libraries(zc_tests PRIVATE zc Catch2::Catch2WithMain)
  zc_set_warnings(zc_tests)
  zc_enable_sanitizers(zc_tests)

  include(Catch)
  catch_discover_tests(zc_tests)
endif()

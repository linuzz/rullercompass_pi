cmake_minimum_required(VERSION 3.16)

project(navtools_pi VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(NAVTOOLS_BUILD_TESTS "Compila os testes da geometria náutica" ON)
option(NAVTOOLS_BUILD_PLUGIN "Compila o plugin OpenCPN navtools_pi" ON)

add_library(navtools_core STATIC src/core/nav_geometry.cpp)
target_include_directories(navtools_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/core")
if(MSVC)
  target_compile_options(navtools_core PRIVATE /utf-8 /W4 /EHsc)
else()
  target_compile_options(navtools_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(NAVTOOLS_BUILD_TESTS)
  enable_testing()
  add_executable(navtools_tests tests/test_geometry.cpp)
  target_link_libraries(navtools_tests PRIVATE navtools_core)
  if(MSVC)
    target_compile_options(navtools_tests PRIVATE /utf-8 /W4 /EHsc)
  else()
    target_compile_options(navtools_tests PRIVATE -Wall -Wextra -Wpedantic)
  endif()
  add_test(NAME geometry COMMAND navtools_tests)
endif()

if(NAVTOOLS_BUILD_PLUGIN)
  if(WIN32)
    set(wxWidgets_USE_UNICODE ON)
    set(wxWidgets_USE_STATIC OFF)
    set(wxWidgets_USE_UNIVERSAL OFF)
    if(NOT wxWidgets_CONFIGURATION)
      set(wxWidgets_CONFIGURATION mswu)
    endif()
  endif()

  find_package(wxWidgets REQUIRED COMPONENTS core base xml)
  include(${wxWidgets_USE_FILE})
  find_package(OpenGL REQUIRED)

  set(NAVTOOLS_PLUGIN_SOURCES
      src/navtools_pi.cpp
      src/navtools_panel.cpp
      src/overlay_draw.cpp)
  if(WIN32)
    list(APPEND NAVTOOLS_PLUGIN_SOURCES src/navtools_pi.rc)
  endif()

  add_library(navtools_pi SHARED ${NAVTOOLS_PLUGIN_SOURCES})
  target_include_directories(navtools_pi PRIVATE
                             "${CMAKE_CURRENT_SOURCE_DIR}/src"
                             "${CMAKE_CURRENT_SOURCE_DIR}/src/core"
                             "${CMAKE_CURRENT_SOURCE_DIR}/libs/opencpn-api")
  target_link_libraries(navtools_pi PRIVATE navtools_core ${wxWidgets_LIBRARIES} OpenGL::GL)
  target_compile_definitions(navtools_pi PRIVATE NAVTOOLS_VERSION="${PROJECT_VERSION}")

  if(MSVC)
    target_compile_options(navtools_pi PRIVATE /utf-8 /W3 /EHsc)
    target_compile_definitions(navtools_pi PRIVATE WXUSINGDLL UNICODE _UNICODE MAKING_PLUGIN NOMINMAX)
    if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
      message(FATAL_ERROR "navtools_pi para Windows é x64. Reconfigure com -A x64.")
    endif()
    target_link_libraries(navtools_pi PRIVATE
                          "${CMAKE_CURRENT_SOURCE_DIR}/libs/opencpn-api/msvc-wx33-x64/opencpn.lib")
    set_target_properties(navtools_pi PROPERTIES
                          PREFIX ""
                          OUTPUT_NAME "navtools_pi"
                          SUFFIX ".dll")
  else()
    target_compile_options(navtools_pi PRIVATE -Wall -Wextra -Wno-unused-parameter)
    # GetCanvasPixLL, os construtores de opencpn_plugin_* e o restante da API
    # são resolvidos quando o OpenCPN carrega o .so.
    target_link_options(navtools_pi PRIVATE "LINKER:--unresolved-symbols=ignore-all")
    set_target_properties(navtools_pi PROPERTIES
                          PREFIX "lib"
                          OUTPUT_NAME "navtools_pi"
                          NO_SONAME ON)
  endif()

  if(WIN32 AND wxWidgets_LIB_DIR)
    target_include_directories(navtools_pi BEFORE PRIVATE "${wxWidgets_LIB_DIR}/mswu")
  endif()

  if(WIN32)
    set(NAVTOOLS_TARGET "msvc-wx32")
    set(NAVTOOLS_TARGET_VERSION "10")
    set(NAVTOOLS_TARGET_ARCH "x86_64")
    set(NAVTOOLS_PKG_NAME "navtools_pi-${PROJECT_VERSION}_${NAVTOOLS_TARGET}-${NAVTOOLS_TARGET_VERSION}-${NAVTOOLS_TARGET_ARCH}")
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/cmake/metadata.xml.in"
                   "${CMAKE_CURRENT_BINARY_DIR}/metadata.xml" @ONLY)
    set(NAVTOOLS_PKG_DIR "${CMAKE_CURRENT_BINARY_DIR}/package")
    add_custom_target(package_plugin
      COMMAND ${CMAKE_COMMAND} -E rm -rf "${NAVTOOLS_PKG_DIR}"
      COMMAND ${CMAKE_COMMAND} -E rm -f "${CMAKE_CURRENT_BINARY_DIR}/${NAVTOOLS_PKG_NAME}.tar.gz"
      COMMAND ${CMAKE_COMMAND} -E make_directory "${NAVTOOLS_PKG_DIR}/${NAVTOOLS_PKG_NAME}/plugins/navtools_pi/data"
      COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:navtools_pi>"
              "${NAVTOOLS_PKG_DIR}/${NAVTOOLS_PKG_NAME}/plugins/navtools_pi.dll"
      COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/data/toolbar.svg"
              "${NAVTOOLS_PKG_DIR}/${NAVTOOLS_PKG_NAME}/plugins/navtools_pi/data/toolbar.svg"
      COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_BINARY_DIR}/metadata.xml"
              "${NAVTOOLS_PKG_DIR}/${NAVTOOLS_PKG_NAME}/metadata.xml"
      COMMAND ${CMAKE_COMMAND} -E chdir "${NAVTOOLS_PKG_DIR}"
              ${CMAKE_COMMAND} -E tar "cfz" "${CMAKE_CURRENT_BINARY_DIR}/${NAVTOOLS_PKG_NAME}.tar.gz"
              --format=gnutar "${NAVTOOLS_PKG_NAME}"
      WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
      DEPENDS navtools_pi
      COMMENT "Gera o tarball do Plugin Manager (${NAVTOOLS_PKG_NAME}.tar.gz)"
      VERBATIM)
  endif()
endif()

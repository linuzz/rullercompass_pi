cmake_minimum_required(VERSION 3.16)

project(navtools_pi VERSION 1.0.11 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# OpenCPN 5.12 no Windows é Win32 e carrega wxmsw32u_*_vc14x.dll com /MD.
if(MSVC)
  add_compile_options(/utf-8)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
endif()

option(NAVTOOLS_BUILD_TESTS "Compila os testes da geometria náutica" ON)
option(NAVTOOLS_BUILD_PLUGIN "Compila o plugin OpenCPN navtools_pi" ON)

find_package(Python3 COMPONENTS Interpreter REQUIRED)

add_library(navtools_core STATIC src/core/nav_geometry.cpp src/core/nav_session.cpp src/core/pencil_mark.cpp)
target_include_directories(navtools_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/core")
if(MSVC)
  target_compile_options(navtools_core PRIVATE /utf-8 /W4 /EHsc)
else()
  target_compile_options(navtools_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(NAVTOOLS_BUILD_TESTS)
  enable_testing()
  add_executable(navtools_tests tests/test_geometry.cpp tests/test_pencil.cpp)
  target_link_libraries(navtools_tests PRIVATE navtools_core)
  if(MSVC)
    target_compile_options(navtools_tests PRIVATE /utf-8 /W4 /EHsc)
  else()
    target_compile_options(navtools_tests PRIVATE -Wall -Wextra -Wpedantic)
  endif()
  add_test(NAME geometry COMMAND navtools_tests)
  add_test(NAME i18n COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_i18n.py")
  add_test(NAME metadata COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_metadata_encoding.py")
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

  find_package(wxWidgets REQUIRED COMPONENTS core base)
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
    if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
      message(FATAL_ERROR "navtools_pi para o OpenCPN 5.12 no Windows é Win32. Reconfigure com -A Win32.")
    endif()
    target_link_libraries(navtools_pi PRIVATE
                          "${CMAKE_CURRENT_SOURCE_DIR}/libs/opencpn-api/msvc-wx32/opencpn.lib")
    set_target_properties(navtools_pi PROPERTIES
                          PREFIX ""
                          OUTPUT_NAME "navtools_pi"
                          SUFFIX ".dll")
  else()
    target_compile_options(navtools_pi PRIVATE -Wall -Wextra -Wno-unused-parameter)
    # GetCanvasPixLL, GetDoubleCanvasPixLL, os construtores de opencpn_plugin_* e o restante da API
    # são resolvidos quando o OpenCPN carrega o .so.
    target_link_options(navtools_pi PRIVATE "LINKER:--unresolved-symbols=ignore-all")
    set_target_properties(navtools_pi PROPERTIES
                          PREFIX "lib"
                          OUTPUT_NAME "navtools_pi"
                          NO_SONAME ON
                          SKIP_BUILD_RPATH ON)
  endif()

  if(WIN32 AND wxWidgets_LIB_DIR)
    target_include_directories(navtools_pi BEFORE PRIVATE "${wxWidgets_LIB_DIR}/mswu")
  endif()

  # Catálogo gettext opencpn-navtools_pi. msgfmt entra quando está no PATH
  # (o job de Linux instala gettext). Sem msgfmt, compile_po.py grava o .mo:
  # o runner Windows do Actions não traz gettext.
  set(NAVTOOLS_CATALOG "opencpn-navtools_pi")
  set(NAVTOOLS_LOCALE_ROOT "${CMAKE_CURRENT_BINARY_DIR}/locale")
  set(NAVTOOLS_MO_PT_BR "${NAVTOOLS_LOCALE_ROOT}/pt_BR/LC_MESSAGES/${NAVTOOLS_CATALOG}.mo")
  set(NAVTOOLS_MO_PT "${NAVTOOLS_LOCALE_ROOT}/pt/LC_MESSAGES/${NAVTOOLS_CATALOG}.mo")
  add_custom_command(
    OUTPUT "${NAVTOOLS_MO_PT_BR}" "${NAVTOOLS_MO_PT}"
    COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/cmake/compile_po.py"
            --po "${CMAKE_CURRENT_SOURCE_DIR}/po/pt_BR.po"
            --catalog "${NAVTOOLS_CATALOG}"
            --out "${NAVTOOLS_LOCALE_ROOT}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/po/pt_BR.po"
            "${CMAKE_CURRENT_SOURCE_DIR}/cmake/compile_po.py"
    COMMENT "Compila o catálogo opencpn-navtools_pi (pt_BR e pt)"
    VERBATIM)
  add_custom_target(navtools_translations DEPENDS "${NAVTOOLS_MO_PT_BR}" "${NAVTOOLS_MO_PT}")
  add_dependencies(navtools_pi navtools_translations)

  if(WIN32)
    set(NAVTOOLS_TARGET "msvc-wx32")
    set(NAVTOOLS_TARGET_VERSION "10")
    set(NAVTOOLS_TARGET_ARCH "x86")
    set(NAVTOOLS_PKG_NAME "navtools_pi-${PROJECT_VERSION}_${NAVTOOLS_TARGET}-${NAVTOOLS_TARGET_VERSION}-${NAVTOOLS_TARGET_ARCH}")
    set(NAVTOOLS_TARBALL_URL "https://github.com/linuzz/rullercompass_pi/releases/download/latest/${NAVTOOLS_PKG_NAME}.tar.gz")
    # O template fica em UTF-8. O metadata empacotado sai em Windows-1252:
    # o OpenCPN 5.12 mostra summary/description com wxString(const char*).
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/cmake/metadata.xml.in"
                   "${CMAKE_CURRENT_BINARY_DIR}/metadata.utf8.xml" @ONLY)
    set(NAVTOOLS_PKG_DIR "${CMAKE_CURRENT_BINARY_DIR}/package")
    add_custom_target(package_plugin
      COMMAND "${Python3_EXECUTABLE}"
              "${CMAKE_CURRENT_SOURCE_DIR}/cmake/write_win_metadata.py"
              "${CMAKE_CURRENT_BINARY_DIR}/metadata.utf8.xml"
              "${CMAKE_CURRENT_BINARY_DIR}/metadata.xml"
      COMMAND ${CMAKE_COMMAND} -E rm -rf "${NAVTOOLS_PKG_DIR}"
      COMMAND ${CMAKE_COMMAND} -E rm -f "${CMAKE_CURRENT_BINARY_DIR}/${NAVTOOLS_PKG_NAME}.tar.gz"
      COMMAND ${CMAKE_COMMAND} -E make_directory "${NAVTOOLS_PKG_DIR}/${NAVTOOLS_PKG_NAME}/plugins/navtools_pi/data"
      COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:navtools_pi>"
              "${NAVTOOLS_PKG_DIR}/${NAVTOOLS_PKG_NAME}/plugins/navtools_pi.dll"
      COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/data/toolbar.svg"
              "${NAVTOOLS_PKG_DIR}/${NAVTOOLS_PKG_NAME}/plugins/navtools_pi/data/toolbar.svg"
      COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/data/toolbar_rollover.svg"
              "${NAVTOOLS_PKG_DIR}/${NAVTOOLS_PKG_NAME}/plugins/navtools_pi/data/toolbar_rollover.svg"
      COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/data/toolbar_toggled.svg"
              "${NAVTOOLS_PKG_DIR}/${NAVTOOLS_PKG_NAME}/plugins/navtools_pi/data/toolbar_toggled.svg"
      COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_BINARY_DIR}/metadata.xml"
              "${NAVTOOLS_PKG_DIR}/${NAVTOOLS_PKG_NAME}/metadata.xml"
      COMMAND ${CMAKE_COMMAND} -E make_directory
              "${NAVTOOLS_PKG_DIR}/${NAVTOOLS_PKG_NAME}/share/locale/pt_BR/LC_MESSAGES"
      COMMAND ${CMAKE_COMMAND} -E make_directory
              "${NAVTOOLS_PKG_DIR}/${NAVTOOLS_PKG_NAME}/share/locale/pt/LC_MESSAGES"
      COMMAND ${CMAKE_COMMAND} -E copy "${NAVTOOLS_MO_PT_BR}"
              "${NAVTOOLS_PKG_DIR}/${NAVTOOLS_PKG_NAME}/share/locale/pt_BR/LC_MESSAGES/${NAVTOOLS_CATALOG}.mo"
      COMMAND ${CMAKE_COMMAND} -E copy "${NAVTOOLS_MO_PT}"
              "${NAVTOOLS_PKG_DIR}/${NAVTOOLS_PKG_NAME}/share/locale/pt/LC_MESSAGES/${NAVTOOLS_CATALOG}.mo"
      COMMAND ${CMAKE_COMMAND} -E chdir "${NAVTOOLS_PKG_DIR}"
              ${CMAKE_COMMAND} -E tar "cfz" "${CMAKE_CURRENT_BINARY_DIR}/${NAVTOOLS_PKG_NAME}.tar.gz"
              --format=gnutar "${NAVTOOLS_PKG_NAME}"
      WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
      DEPENDS navtools_pi
      COMMENT "Gera o tarball do Plugin Manager (${NAVTOOLS_PKG_NAME}.tar.gz)"
      VERBATIM)
    add_dependencies(package_plugin navtools_translations)
  else()
    # O OpenCPN 5.12 no Ubuntu 24.04 grava PKG_TARGET como ubuntu-${ARCH}
    # (ubuntu-x86_64). O infixo -wx32 só entra no Ubuntu 22.04. O Flatpak
    # oficial do Flathub usa flatpak-x86_64 e a runtime-version do manifesto
    # (25.08 nesta entrega). Os três valores são os que o Importar plugin
    # compara; um build Flatpak ou de outra distro sobrescreve na linha do cmake.
    set(NAVTOOLS_TARGET "ubuntu-x86_64" CACHE STRING
        "Alvo do Plugin Manager no Linux (ubuntu-x86_64 ou flatpak-x86_64)")
    set(NAVTOOLS_TARGET_VERSION "24.04" CACHE STRING
        "Versão do alvo Linux (24.04 no Ubuntu nativo, 25.08 no Flatpak oficial)")
    set(NAVTOOLS_TARGET_ARCH "x86_64" CACHE STRING
        "Arquitetura do alvo Linux")
    if(NAVTOOLS_TARGET STREQUAL "" OR NAVTOOLS_TARGET_VERSION STREQUAL "" OR NAVTOOLS_TARGET_ARCH STREQUAL "")
      message(FATAL_ERROR "NAVTOOLS_TARGET, NAVTOOLS_TARGET_VERSION e NAVTOOLS_TARGET_ARCH não podem ser vazios.")
    endif()
    set(NAVTOOLS_PKG_NAME "navtools_pi-${PROJECT_VERSION}_${NAVTOOLS_TARGET}-${NAVTOOLS_TARGET_VERSION}-${NAVTOOLS_TARGET_ARCH}")
    set(NAVTOOLS_TARBALL_URL "https://github.com/linuzz/rullercompass_pi/releases/download/latest/${NAVTOOLS_PKG_NAME}.tar.gz")
    # O metadata Linux fica em UTF-8. O conversor Windows-1252 é só do tarball Win32:
    # no Linux o OpenCPN lê o resumo na locale UTF-8.
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/cmake/metadata.xml.in"
                   "${CMAKE_CURRENT_BINARY_DIR}/metadata.xml" @ONLY)
    set(NAVTOOLS_PKG_DIR "${CMAKE_CURRENT_BINARY_DIR}/package")
    set(NAVTOOLS_DATA_DIR "${NAVTOOLS_PKG_DIR}/${NAVTOOLS_PKG_NAME}/share/opencpn/plugins/navtools_pi/data")
    add_custom_target(package_plugin
      COMMAND ${CMAKE_COMMAND} -E rm -rf "${NAVTOOLS_PKG_DIR}"
      COMMAND ${CMAKE_COMMAND} -E rm -f "${CMAKE_CURRENT_BINARY_DIR}/${NAVTOOLS_PKG_NAME}.tar.gz"
      COMMAND ${CMAKE_COMMAND} -E make_directory "${NAVTOOLS_PKG_DIR}/${NAVTOOLS_PKG_NAME}/lib/opencpn"
      COMMAND ${CMAKE_COMMAND} -E make_directory "${NAVTOOLS_DATA_DIR}"
      COMMAND ${CMAKE_COMMAND} -E make_directory
              "${NAVTOOLS_PKG_DIR}/${NAVTOOLS_PKG_NAME}/share/locale/pt_BR/LC_MESSAGES"
      COMMAND ${CMAKE_COMMAND} -E make_directory
              "${NAVTOOLS_PKG_DIR}/${NAVTOOLS_PKG_NAME}/share/locale/pt/LC_MESSAGES"
      COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:navtools_pi>"
              "${NAVTOOLS_PKG_DIR}/${NAVTOOLS_PKG_NAME}/lib/opencpn/$<TARGET_FILE_NAME:navtools_pi>"
      COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/data/toolbar.svg"
              "${NAVTOOLS_DATA_DIR}/toolbar.svg"
      COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/data/toolbar_rollover.svg"
              "${NAVTOOLS_DATA_DIR}/toolbar_rollover.svg"
      COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/data/toolbar_toggled.svg"
              "${NAVTOOLS_DATA_DIR}/toolbar_toggled.svg"
      COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_BINARY_DIR}/metadata.xml"
              "${NAVTOOLS_PKG_DIR}/${NAVTOOLS_PKG_NAME}/metadata.xml"
      COMMAND ${CMAKE_COMMAND} -E copy "${NAVTOOLS_MO_PT_BR}"
              "${NAVTOOLS_PKG_DIR}/${NAVTOOLS_PKG_NAME}/share/locale/pt_BR/LC_MESSAGES/${NAVTOOLS_CATALOG}.mo"
      COMMAND ${CMAKE_COMMAND} -E copy "${NAVTOOLS_MO_PT}"
              "${NAVTOOLS_PKG_DIR}/${NAVTOOLS_PKG_NAME}/share/locale/pt/LC_MESSAGES/${NAVTOOLS_CATALOG}.mo"
      COMMAND ${CMAKE_COMMAND} -E chdir "${NAVTOOLS_PKG_DIR}"
              ${CMAKE_COMMAND} -E tar "cfz" "${CMAKE_CURRENT_BINARY_DIR}/${NAVTOOLS_PKG_NAME}.tar.gz"
              --format=gnutar "${NAVTOOLS_PKG_NAME}"
      WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
      DEPENDS navtools_pi
      COMMENT "Gera o tarball do Plugin Manager (${NAVTOOLS_PKG_NAME}.tar.gz)"
      VERBATIM)
    add_dependencies(package_plugin navtools_translations)
  endif()
endif()

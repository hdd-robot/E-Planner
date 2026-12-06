cmake_minimum_required(VERSION 3.16)
project(E-Planner VERSION 0.0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
include(GenerateExportHeader)

# -- Options -------------------------------------------------------------------
option(EPLANNER_BUILD_TESTS "Build the test suite (requires Catch2 v3)" ON)
option(BUILD_SHARED_LIBS "Build libeplanner as a shared library (default: static)" OFF)
option(EPLANNER_WERROR "Treat compiler warnings as errors" OFF)
option(EPLANNER_BUILD_FUZZ "Build the robustness test of the EPDDL front end" OFF)
option(EPLANNER_BUILD_BENCH "Build the measurement programs of the lab notebook" OFF)
# Instrumentation (architecture, section 8.5). When OFF, the corresponding
# code is not compiled at all.
option(EPLANNER_STATS "Compile detailed statistics and sub-phase timing" ON)
option(EPLANNER_TRACE "Compile the trace sink" ON)
set(EPLANNER_SANITIZE "" CACHE STRING
    "Build with a sanitizer: '' (none), 'address' (ASan+UBSan) or 'thread' (TSan)")
set_property(CACHE EPLANNER_SANITIZE PROPERTY STRINGS "" address thread)

if(EPLANNER_SANITIZE STREQUAL "address")
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer
                        -fno-sanitize-recover=all)
    add_link_options(-fsanitize=address,undefined)
elseif(EPLANNER_SANITIZE STREQUAL "thread")
    add_compile_options(-fsanitize=thread -fno-omit-frame-pointer)
    add_link_options(-fsanitize=thread)
elseif(NOT EPLANNER_SANITIZE STREQUAL "")
    message(FATAL_ERROR "Unknown EPLANNER_SANITIZE value: '${EPLANNER_SANITIZE}' "
                        "(expected '', 'address' or 'thread')")
endif()

# Warnings for the project's own code (generated parsers get their own set).
set(EPLANNER_WARNINGS
    -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion
    -Wold-style-cast -Wnon-virtual-dtor -Woverloaded-virtual)
if(EPLANNER_WERROR)
    list(APPEND EPLANNER_WARNINGS -Werror)
endif()

# -- Generated headers ---------------------------------------------------------
set(EPLANNER_GENERATED ${CMAKE_CURRENT_BINARY_DIR}/generated)
# Public: version macros, installed.
configure_file(include/eplanner/Version.hpp.in
               ${EPLANNER_GENERATED}/include/eplanner/Version.hpp @ONLY)
# Internal: build configuration (instrumentation switches), never installed.
foreach(_opt EPLANNER_STATS EPLANNER_TRACE)
    if(${_opt})
        set(${_opt}_VALUE true)
    else()
        set(${_opt}_VALUE false)
    endif()
endforeach()
configure_file(src/core/BuildConfig.hpp.in
               ${EPLANNER_GENERATED}/src/core/BuildConfig.hpp @ONLY)

# -- EPDDL parser (architecture, section 9) ------------------------------------
find_package(BISON 3.5 REQUIRED)
find_package(FLEX 2.6 REQUIRED)
set(EPLANNER_PARSER_DIR ${EPLANNER_GENERATED}/src)
BISON_TARGET(EpddlParser src/epddl/epddl_parser.y ${EPLANNER_PARSER_DIR}/epddl_parser.cpp
    DEFINES_FILE ${EPLANNER_PARSER_DIR}/epddl_parser.hpp
    COMPILE_FLAGS "-Wall -Werror")
FLEX_TARGET(EpddlLexer src/epddl/epddl_lexer.l ${EPLANNER_PARSER_DIR}/epddl_lexer.cpp
    DEFINES_FILE ${EPLANNER_PARSER_DIR}/epddl_lexer.hpp)
ADD_FLEX_BISON_DEPENDENCY(EpddlLexer EpddlParser)
# Generated code gets no project warnings: they are about our code, not
# about the output of Flex and Bison.
set_source_files_properties(${BISON_EpddlParser_OUTPUTS} ${FLEX_EpddlLexer_OUTPUTS}
    PROPERTIES COMPILE_OPTIONS "-w")

# -- Internal code -------------------------------------------------------------
# Everything but the public API, as an object library: linked into
# libeplanner and, directly, into the tests (which need internal symbols that
# a shared libeplanner does not export).
add_library(eplanner_internal OBJECT
    src/core/BuildInfo.cpp
    src/del/Action.cpp
    src/del/Formula.cpp
    src/del/Label.cpp
    src/del/Model.cpp
    src/del/ModelChecker.cpp
    src/del/State.cpp
    src/del/Update.cpp
    src/epddl/Analysis.cpp
    src/epddl/Expansion.cpp
    src/epddl/Loader.cpp
    src/epddl/Parser.cpp
    src/epddl/Requirements.cpp
    src/epddl/Rules.cpp
    src/epddl/Symbols.cpp
    src/epddl/Types.cpp
    src/ground/Actions.cpp
    src/ground/Atoms.cpp
    src/ground/Grounder.cpp
    src/ground/InitialState.cpp
    src/ground/Translation.cpp
    ${BISON_EpddlParser_OUTPUTS}
    ${FLEX_EpddlLexer_OUTPUTS}
)
set_target_properties(eplanner_internal PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_features(eplanner_internal PUBLIC cxx_std_17)
target_compile_options(eplanner_internal PRIVATE ${EPLANNER_WARNINGS})
target_include_directories(eplanner_internal PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${EPLANNER_GENERATED}/src
    ${EPLANNER_GENERATED}/include)
target_compile_definitions(eplanner_internal PUBLIC
    EPLANNER_BUILD_TYPE="${CMAKE_BUILD_TYPE}"
    EPLANNER_SANITIZER="${EPLANNER_SANITIZE}")

# -- Public library ------------------------------------------------------------
# STATIC or SHARED according to BUILD_SHARED_LIBS. Only the symbols marked
# EPLANNER_API are exported (architecture, section 8.2).
add_library(eplanner
    src/api/Version.cpp
    $<TARGET_OBJECTS:eplanner_internal>
)
add_library(eplanner::eplanner ALIAS eplanner)
generate_export_header(eplanner
    BASE_NAME EPLANNER
    EXPORT_MACRO_NAME EPLANNER_API
    EXPORT_FILE_NAME ${EPLANNER_GENERATED}/include/eplanner/Export.hpp)
if(NOT BUILD_SHARED_LIBS)
    # The static library and the internal objects are compiled alike.
    target_compile_definitions(eplanner PUBLIC EPLANNER_STATIC_DEFINE)
    target_compile_definitions(eplanner_internal PUBLIC EPLANNER_STATIC_DEFINE)
endif()
set_target_properties(eplanner PROPERTIES
    VERSION   ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    EXPORT_NAME eplanner
    POSITION_INDEPENDENT_CODE ON
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON)
set_target_properties(eplanner_internal PROPERTIES
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON)
# GCC ignores the visibility of enumerations: their type information and the
# standard templates instantiated on them would be exported. The version
# script lists the public API and makes every other symbol local.
if(BUILD_SHARED_LIBS AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_options(eplanner PRIVATE
        -Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/cmake/eplanner.map)
    set_property(TARGET eplanner APPEND PROPERTY LINK_DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/cmake/eplanner.map)
endif()
target_compile_features(eplanner PUBLIC cxx_std_17)
target_compile_options(eplanner PRIVATE ${EPLANNER_WARNINGS})
target_include_directories(eplanner
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${EPLANNER_GENERATED}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${EPLANNER_GENERATED}/src)
target_compile_definitions(eplanner PRIVATE
    $<TARGET_PROPERTY:eplanner_internal,INTERFACE_COMPILE_DEFINITIONS>)

# -- Command -------------------------------------------------------------------
add_executable(e-planner src/cli/main.cpp)
file(RELATIVE_PATH _eplanner_rpath
    ${CMAKE_INSTALL_FULL_BINDIR} ${CMAKE_INSTALL_FULL_LIBDIR})
set_target_properties(e-planner PROPERTIES INSTALL_RPATH "$ORIGIN/${_eplanner_rpath}")
target_compile_options(e-planner PRIVATE ${EPLANNER_WARNINGS})
target_link_libraries(e-planner PRIVATE eplanner)
target_include_directories(e-planner PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

# -- Install and export (find_package(E-Planner)) ------------------------------
install(TARGETS eplanner e-planner
    EXPORT E-PlannerTargets
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(FILES
    include/eplanner/EPlanner.hpp
    include/eplanner/BuildInfo.hpp
    ${EPLANNER_GENERATED}/include/eplanner/Version.hpp
    ${EPLANNER_GENERATED}/include/eplanner/Export.hpp
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/eplanner)
install(EXPORT E-PlannerTargets
    NAMESPACE eplanner::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/E-Planner)
configure_package_config_file(cmake/E-PlannerConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/E-PlannerConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/E-Planner)
# Before 1.0, a minor version may break the API: only the same minor matches.
write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/E-PlannerConfigVersion.cmake
    COMPATIBILITY SameMinorVersion)
install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/E-PlannerConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/E-PlannerConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/E-Planner)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/e-planner)

# -- Measurement programs (lab notebook campaigns) -------------------------------
if(EPLANNER_BUILD_BENCH)
    add_executable(e-planner-ground-stats bench/ground_stats.cpp)
    target_compile_options(e-planner-ground-stats PRIVATE ${EPLANNER_WARNINGS})
    target_link_libraries(e-planner-ground-stats PRIVATE eplanner_internal eplanner)
endif()

# -- Tests (Catch2 v3) ---------------------------------------------------------
if(EPLANNER_BUILD_TESTS)
    find_package(Catch2 3 REQUIRED)
    include(CTest)
    include(Catch)

    add_executable(e-planner-tests
        tests/unit/test_id.cpp
        tests/unit/test_bitset.cpp
        tests/unit/test_build_info.cpp
        tests/unit/test_version.cpp
        tests/unit/del/test_formula.cpp
        tests/unit/del/test_model_checking.cpp
        tests/unit/del/test_canonicalize.cpp
        tests/unit/del/test_update.cpp
        tests/unit/epddl/test_parser_instances.cpp
        tests/unit/epddl/test_parser_guide.cpp
        tests/unit/epddl/test_parser_errors.cpp
        tests/unit/epddl/test_requirements.cpp
        tests/unit/epddl/test_loader.cpp
        tests/unit/epddl/test_analysis.cpp
        tests/unit/ground/test_actions.cpp
        tests/unit/ground/test_atoms.cpp
        tests/unit/ground/test_initial_state.cpp
        tests/unit/ground/test_translation.cpp
    )
    target_compile_definitions(e-planner-tests PRIVATE
        EPLANNER_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_options(e-planner-tests PRIVATE ${EPLANNER_WARNINGS})
    target_link_libraries(e-planner-tests PRIVATE
        eplanner_internal eplanner Catch2::Catch2WithMain)

    # TSan aborts with "unexpected memory mapping" on Linux kernels with high
    # ASLR entropy: run the test programs with ASLR disabled.
    set(_launcher "")
    if(EPLANNER_SANITIZE STREQUAL "thread" AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
        find_program(SETARCH_EXECUTABLE setarch)
        if(SETARCH_EXECUTABLE)
            set(_launcher ${SETARCH_EXECUTABLE} ${CMAKE_SYSTEM_PROCESSOR} -R)
            set_target_properties(e-planner-tests e-planner PROPERTIES
                CROSSCOMPILING_EMULATOR "${_launcher}")
        endif()
    endif()
    catch_discover_tests(e-planner-tests)

    # Command line.
    add_test(NAME cli.version COMMAND e-planner --version)
    set_tests_properties(cli.version PROPERTIES
        PASS_REGULAR_EXPRESSION "^e-planner ${PROJECT_VERSION}\n")
    add_test(NAME cli.help COMMAND e-planner --help)
    set_tests_properties(cli.help PROPERTIES PASS_REGULAR_EXPRESSION "Usage: e-planner")
    add_test(NAME cli.no-argument COMMAND e-planner)
    add_test(NAME cli.unknown-command COMMAND e-planner frobnicate)
    set_tests_properties(cli.no-argument cli.unknown-command PROPERTIES WILL_FAIL TRUE)

    # Robustness of the EPDDL front end: a short run in the test suite; long
    # runs by hand (architecture, section 12).
    if(EPLANNER_BUILD_FUZZ)
        add_executable(e-planner-fuzz-epddl tests/fuzz/fuzz_epddl.cpp)
        target_compile_options(e-planner-fuzz-epddl PRIVATE ${EPLANNER_WARNINGS})
        target_link_libraries(e-planner-fuzz-epddl PRIVATE eplanner_internal eplanner)
        if(_launcher)
            set_target_properties(e-planner-fuzz-epddl PROPERTIES
                CROSSCOMPILING_EMULATOR "${_launcher}")
        endif()
        add_test(NAME fuzz.epddl COMMAND e-planner-fuzz-epddl
                 ${CMAKE_CURRENT_SOURCE_DIR}/examples/e-ipc26 500 1)
    endif()

    # A shared library exports the public API only.
    if(BUILD_SHARED_LIBS AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
        add_test(NAME exports COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/scripts/check-exports.sh
                 $<TARGET_FILE:eplanner>)
    endif()
endif()

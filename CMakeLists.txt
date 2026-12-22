cmake_minimum_required(VERSION 3.21)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

project(Auto_Macro VERSION 2.0.0 LANGUAGES CXX)

option(GDSOLVER_BUILD_DP "Build the shared search core and its standalone CLI" ON)
option(GDSOLVER_BUILD_MOD "Build the Geode mod (requires GEODE_SDK)" ON)
option(GDSOLVER_TEST_INSTRUMENTS "Build test-only instruments" OFF)
set(GDSOLVER_EXE_GUARD "" CACHE STRING "Exe guard: empty = default, ON or OFF to force")

if (MSVC)
    foreach (kind EXE SHARED)
        string(REGEX REPLACE "/INCREMENTAL[^ ]*" "" CMAKE_${kind}_LINKER_FLAGS_RELWITHDEBINFO
               "${CMAKE_${kind}_LINKER_FLAGS_RELWITHDEBINFO}")
        string(APPEND CMAKE_${kind}_LINKER_FLAGS_RELWITHDEBINFO " /INCREMENTAL:NO /OPT:REF /OPT:ICF")
    endforeach()
endif()

set(GDSOLVER_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/vendor/gdsolver")
add_subdirectory(${GDSOLVER_ROOT}/dp ${CMAKE_CURRENT_BINARY_DIR}/gdsolver_dp)

add_executable(panelgeomtest EXCLUDE_FROM_ALL ${GDSOLVER_ROOT}/tools/panel_geom_test.cpp)
add_executable(planroundtrip EXCLUDE_FROM_ALL ${GDSOLVER_ROOT}/tools/plan_roundtrip_test.cpp)
target_include_directories(panelgeomtest PRIVATE ${GDSOLVER_ROOT}/src)
target_compile_features(panelgeomtest PRIVATE cxx_std_17)
target_include_directories(planroundtrip PRIVATE ${GDSOLVER_ROOT}/src)
target_compile_features(planroundtrip PRIVATE cxx_std_17)

if (GDSOLVER_BUILD_MOD)
    file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS ${GDSOLVER_ROOT}/src/*.cpp)
    list(REMOVE_ITEM SOURCES ${GDSOLVER_ROOT}/src/mod/dp_bridge2.cpp)
    add_library(${PROJECT_NAME} SHARED ${SOURCES})
    target_include_directories(${PROJECT_NAME} PRIVATE ${GDSOLVER_ROOT}/src)
    # Geode's hook classes are discovered from their generated modify records. Keep
    # those records in the DLL even when the corresponding code has no ordinary call
    # site (the level-selection and menu hooks are intentionally event driven).
    if (MSVC)
        target_link_options(${PROJECT_NAME} PRIVATE "/OPT:NOREF")
    endif()
    if (GDSOLVER_TEST_INSTRUMENTS)
        target_compile_definitions(${PROJECT_NAME} PRIVATE GDSOLVER_TEST_INSTRUMENTS=1)
    endif()
    if (NOT GDSOLVER_EXE_GUARD STREQUAL "")
        if (GDSOLVER_EXE_GUARD)
            target_compile_definitions(${PROJECT_NAME} PRIVATE GDSOLVER_EXE_GUARD=1)
        else()
            target_compile_definitions(${PROJECT_NAME} PRIVATE GDSOLVER_EXE_GUARD=0)
        endif()
    endif()

    add_library(gdsolver_dpcore2 STATIC ${GDSOLVER_ROOT}/src/mod/dp_bridge2.cpp)
    target_include_directories(gdsolver_dpcore2 PRIVATE ${GDSOLVER_ROOT}/src)
    target_link_libraries(gdsolver_dpcore2 PRIVATE gdsolver_dp)
    set_target_properties(gdsolver_dpcore2 PROPERTIES POSITION_INDEPENDENT_CODE ON)
    gdsolver_dp_options(gdsolver_dpcore2)
    target_link_libraries(${PROJECT_NAME} gdsolver_dpcore gdsolver_dpcore2)

    set(GDSOLVER_SDK_IS_6 OFF)
    if (DEFINED ENV{GEODE_SDK} AND EXISTS "$ENV{GEODE_SDK}/VERSION")
        file(STRINGS "$ENV{GEODE_SDK}/VERSION" GDSOLVER_SDK_VERSION LIMIT_COUNT 1)
        if (GDSOLVER_SDK_VERSION MATCHES "^6\\.")
            set(GDSOLVER_SDK_IS_6 ON)
        endif()
    endif()
    if (WIN32 AND GEODE_GD_VERSION MATCHES "^2\\.209" AND NOT GDSOLVER_SDK_IS_6)
        set(GDSOLVER_COCOS_EXTRA_LIB ${CMAKE_BINARY_DIR}/libcocos2d_209extra.lib)
        add_custom_command(OUTPUT ${GDSOLVER_COCOS_EXTRA_LIB}
            COMMAND ${CMAKE_LINKER} /lib /nologo /machine:x64 /def:${GDSOLVER_ROOT}/tools/libcocos2d_209extra.def
                    /out:${GDSOLVER_COCOS_EXTRA_LIB}
            DEPENDS ${GDSOLVER_ROOT}/tools/libcocos2d_209extra.def
            VERBATIM)
        add_custom_target(gdsolver_cocos_extra DEPENDS ${GDSOLVER_COCOS_EXTRA_LIB})
        add_dependencies(${PROJECT_NAME} gdsolver_cocos_extra)
        target_link_libraries(${PROJECT_NAME} ${GDSOLVER_COCOS_EXTRA_LIB})
    endif()

    if (NOT DEFINED ENV{GEODE_SDK})
        message(FATAL_ERROR "Unable to find Geode SDK! Please define GEODE_SDK or configure with -DGDSOLVER_BUILD_MOD=OFF")
    endif()
    add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)
    CPMAddPackage("gh:maxnut/GDReplayFormat#d8d2f0b1193a46cdf47b413dc832616dd052b6a9")
    target_link_libraries(${PROJECT_NAME} libGDR)

    if (GEODE_VERSION VERSION_GREATER_EQUAL 6)
        target_compile_definitions(${PROJECT_NAME} PRIVATE GDSOLVER_GEODE6=1)
    endif()
    setup_geode_mod(${PROJECT_NAME})
endif()

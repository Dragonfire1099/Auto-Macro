
add_library(gdsolver_dp INTERFACE)
target_include_directories(gdsolver_dp INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(gdsolver_dp INTERFACE cxx_std_17)

function(gdsolver_dp_options target)
    if (MSVC)

        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8 /bigobj
            $<$<CONFIG:RelWithDebInfo>:/Ob2>)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -O2)
    endif()
endfunction()

add_library(gdsolver_dpcore STATIC src/dpcore.cpp)
target_link_libraries(gdsolver_dpcore PUBLIC gdsolver_dp)
set_target_properties(gdsolver_dpcore PROPERTIES POSITION_INDEPENDENT_CODE ON)
gdsolver_dp_options(gdsolver_dpcore)

if (NOT GDSOLVER_BUILD_DP)
    return()
endif()

add_executable(leveldp src/leveldp_main.cpp)
target_link_libraries(leveldp PRIVATE gdsolver_dpcore)

add_executable(seqcall EXCLUDE_FROM_ALL src/seqcall_main.cpp)
target_link_libraries(seqcall PRIVATE gdsolver_dp)

add_executable(dptest src/dptest_main.cpp)
target_link_libraries(dptest PRIVATE gdsolver_dp)

gdsolver_dp_options(leveldp)
gdsolver_dp_options(seqcall)
gdsolver_dp_options(dptest)

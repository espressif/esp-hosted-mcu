# Off-target test of the CP RPC registry: range lookup, and public-API handlers
# that return their own buffer (RPC V1) sent through the one output form, under ASan.
#
#   cmake -S tests/unit/eh_cp_rpc_registry -B build_unit_rpc_registry && cmake --build build_unit_rpc_registry && ctest --test-dir build_unit_rpc_registry

cmake_minimum_required(VERSION 3.16)
project(eh_cp_rpc_registry_unit C)

set(CMAKE_C_STANDARD 11)
set(REPO ${CMAKE_CURRENT_SOURCE_DIR}/../../..)
set(RPC ${REPO}/coprocessor/features/eh_cp_feat_rpc)
if(DEFINED ENV{IDF_PATH} AND NOT EXISTS ${REPO}/.deps/esp-idf/components)
    set(IDF $ENV{IDF_PATH})
else()
    set(IDF ${REPO}/.deps/esp-idf)
endif()

enable_testing()

add_executable(test_eh_cp_rpc_registry
    test_eh_cp_rpc_registry.c
    ${RPC}/src/eh_cp_feat_rpc_registries.c
)
target_include_directories(test_eh_cp_rpc_registry PRIVATE
    stub
    ${RPC}/include
    ${RPC}/internal_include
    ${RPC}/src
    ${IDF}/components/esp_common/include
)
set_source_files_properties(test_eh_cp_rpc_registry.c
    PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Werror")

include(CheckCCompilerFlag)
set(CMAKE_REQUIRED_LINK_OPTIONS -fsanitize=address)
check_c_compiler_flag(-fsanitize=address HAVE_ASAN)
unset(CMAKE_REQUIRED_LINK_OPTIONS)
if(HAVE_ASAN)
    target_compile_options(test_eh_cp_rpc_registry PRIVATE -fsanitize=address -fno-omit-frame-pointer)
    target_link_options(test_eh_cp_rpc_registry PRIVATE -fsanitize=address)
endif()

# Leak checks run where LeakSanitizer exists (Linux, as in CI); macOS ASan has none.
add_test(NAME eh_cp_rpc_registry COMMAND test_eh_cp_rpc_registry)

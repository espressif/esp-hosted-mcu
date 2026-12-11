# Off-target test of the CP protobuf-c message helper (src/pbc/pbc_buf.c):
# payload setup by msg id, and ownership. AddressSanitizer flags a free of a
# borrowed field; on Linux it also reports owned memory that is not freed.
#
#   cmake -S tests/unit/eh_cp_pbc_msg -B build_unit_pbc_msg && cmake --build build_unit_pbc_msg && ctest --test-dir build_unit_pbc_msg

cmake_minimum_required(VERSION 3.16)
project(eh_cp_pbc_msg_unit C)

set(CMAKE_C_STANDARD 11)
set(REPO ${CMAKE_CURRENT_SOURCE_DIR}/../../..)
set(PBC ${REPO}/common/serializers/third_party/msg_codec/protobuf-c)
set(EXT_V2 ${REPO}/coprocessor/features/eh_cp_feat_rpc_ext_v2)

enable_testing()

add_executable(test_eh_cp_pbc_msg
    test_eh_cp_pbc_msg.c
    ${EXT_V2}/src/pbc/pbc_buf.c
    ${REPO}/common/serializers/eh_proto_v2/src/gen_v2.c
    ${PBC}/protobuf-c/protobuf-c.c
)
target_include_directories(test_eh_cp_pbc_msg PRIVATE
    stub
    ${EXT_V2}/private_include
    ${REPO}/common/serializers/eh_proto_v2/include
    ${PBC}
)
set_source_files_properties(test_eh_cp_pbc_msg.c ${EXT_V2}/src/pbc/pbc_buf.c
    PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Werror")
# The test makes the helper's calloc fail on demand.
set_source_files_properties(${EXT_V2}/src/pbc/pbc_buf.c
    PROPERTIES COMPILE_DEFINITIONS "calloc=test_calloc")

include(CheckCCompilerFlag)
set(CMAKE_REQUIRED_LINK_OPTIONS -fsanitize=address)
check_c_compiler_flag(-fsanitize=address HAVE_ASAN)
unset(CMAKE_REQUIRED_LINK_OPTIONS)
if(HAVE_ASAN)
    target_compile_options(test_eh_cp_pbc_msg PRIVATE -fsanitize=address -fno-omit-frame-pointer)
    target_link_options(test_eh_cp_pbc_msg PRIVATE -fsanitize=address)
endif()

add_test(NAME eh_cp_pbc_msg COMMAND test_eh_cp_pbc_msg)
if(HAVE_ASAN AND NOT APPLE)
    set_tests_properties(eh_cp_pbc_msg PROPERTIES ENVIRONMENT "ASAN_OPTIONS=detect_leaks=1")
endif()

# Off-target test of the nanopb DPP URI event: the CP nanopb codec encodes it and
# protobuf-c (as on the host) decodes it. IDF Wi-Fi types come from $IDF_PATH or .deps/esp-idf.
#
#   cmake -S tests/unit/eh_cp_npb_evt -B build_unit_npb_evt && cmake --build build_unit_npb_evt && ctest --test-dir build_unit_npb_evt

cmake_minimum_required(VERSION 3.16)
project(eh_cp_npb_evt_unit C)

set(CMAKE_C_STANDARD 11)
set(REPO ${CMAKE_CURRENT_SOURCE_DIR}/../../..)
set(NPB ${REPO}/common/serializers/third_party/msg_codec/nanopb)
set(PBC ${REPO}/common/serializers/third_party/msg_codec/protobuf-c)
set(PROTO ${REPO}/common/serializers/eh_proto_v2)
set(EXT_V2 ${REPO}/coprocessor/features/eh_cp_feat_rpc_ext_v2)
if(DEFINED ENV{IDF_PATH} AND NOT EXISTS ${REPO}/.deps/esp-idf/components)
    set(IDF $ENV{IDF_PATH})
else()
    set(IDF ${REPO}/.deps/esp-idf)
endif()

enable_testing()

add_executable(test_eh_cp_npb_evt
    test_eh_cp_npb_evt_dpp.c
    ${EXT_V2}/src/npb/npb_evt.c
    ${EXT_V2}/src/npb/npb_buf.c
    ${PROTO}/src/gen_v2_npb.c
    ${NPB}/pb_common.c
    ${NPB}/pb_encode.c
    ${NPB}/pb_decode.c
    ${PROTO}/src/gen_v2.c
    ${PBC}/protobuf-c/protobuf-c.c
)
target_compile_definitions(test_eh_cp_npb_evt PRIVATE MSG_CODEC_NANOPB=1 PB_FIELD_32BIT PB_ENABLE_MALLOC)
target_include_directories(test_eh_cp_npb_evt PRIVATE
    stub
    ${EXT_V2}/private_include
    ${REPO}/common/eh_common/include
    ${PROTO}/include
    ${REPO}/common/serializers/third_party/msg_codec/include
    ${NPB}
    ${PBC}
    ${IDF}/components/esp_wifi/include
    ${IDF}/components/esp_wifi/include/local
    ${IDF}/components/esp_common/include
    ${IDF}/components/esp_event/include
    ${IDF}/components/esp_hw_support/include
    ${IDF}/components/esp_netif/include
    ${IDF}/components/wpa_supplicant/esp_supplicant/include
    ${IDF}/components/soc/esp32c6/include
)
set_source_files_properties(test_eh_cp_npb_evt_dpp.c ${EXT_V2}/src/npb/npb_buf.c
    PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Werror")

include(CheckCCompilerFlag)
set(CMAKE_REQUIRED_LINK_OPTIONS -fsanitize=address)
check_c_compiler_flag(-fsanitize=address HAVE_ASAN)
unset(CMAKE_REQUIRED_LINK_OPTIONS)
if(HAVE_ASAN)
    target_compile_options(test_eh_cp_npb_evt PRIVATE -fsanitize=address -fno-omit-frame-pointer)
    target_link_options(test_eh_cp_npb_evt PRIVATE -fsanitize=address)
endif()

add_test(NAME eh_cp_npb_evt COMMAND test_eh_cp_npb_evt)
if(HAVE_ASAN)
    set_tests_properties(eh_cp_npb_evt PROPERTIES ENVIRONMENT "ASAN_OPTIONS=detect_stack_use_after_return=1")
endif()

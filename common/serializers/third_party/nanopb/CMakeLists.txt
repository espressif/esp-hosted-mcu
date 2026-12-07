# SPDX-License-Identifier: Apache-2.0
#
# nanopb runtime, used by the CP RPC V2 nanopb codec.
# Source: the msg_codec/nanopb submodule (https://github.com/nanopb/nanopb),
# next to the protobuf-c submodule.
#
# PB_FIELD_32BIT and PB_ENABLE_MALLOC change struct layouts in pb.h, so they
# are PUBLIC: every user of pb.h must see the same values.

set(NANOPB_DIR "${CMAKE_CURRENT_LIST_DIR}/../msg_codec/nanopb")

add_library(nanopb STATIC
    "${NANOPB_DIR}/pb_common.c"
    "${NANOPB_DIR}/pb_decode.c"
    "${NANOPB_DIR}/pb_encode.c"
)

target_include_directories(nanopb PUBLIC "${NANOPB_DIR}")
target_compile_definitions(nanopb PUBLIC PB_FIELD_32BIT PB_ENABLE_MALLOC)

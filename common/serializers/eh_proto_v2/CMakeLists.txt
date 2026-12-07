# SPDX-License-Identifier: Apache-2.0
# eh_proto_v2 — Rpc protobuf (V2, formerly MCU V1)

set(srcs "")
set(v2_protobuf_c FALSE)
# protobuf-c V2 code: the host side, and the CP unless it uses nanopb.
# Keying on the V2 feature readiness (not CP_FOR_MCU) lets
# CP_FOR_LINUX_802_3 + V2 link as well.
if(CONFIG_ESP_HOSTED_HOST_FEAT_RPC_EXT_V2_READY OR
   (CONFIG_ESP_HOSTED_CP_FEAT_RPC_EXT_V2_READY AND NOT CONFIG_ESP_HOSTED_CP_RPC_CODEC_NANOPB))
    set(v2_protobuf_c TRUE)
    list(APPEND srcs
        "src/gen_v2.c"
        "src/gen_v2_names.c"
        "src/eh_rpc_id_map_v2_asserts.c"
    )
endif()
if(CONFIG_ESP_HOSTED_CP_FEAT_RPC_EXT_V2_READY AND CONFIG_ESP_HOSTED_CP_RPC_CODEC_NANOPB)
    list(APPEND srcs "src/gen_v2_npb.c")
endif()
# Stub TU so add_library doesn't fail when no sources are gated in.
if(NOT srcs)
    set(stub "${CMAKE_CURRENT_BINARY_DIR}/eh_proto_v2_empty.c")
    file(WRITE "${stub}" "/* empty stub */\n")
    list(APPEND srcs "${stub}")
endif()

add_library(eh_proto_v2 STATIC ${srcs})

target_include_directories(eh_proto_v2
    PUBLIC
        "include"
)

target_link_libraries(eh_proto_v2 PUBLIC eh_common)
if(v2_protobuf_c)
    target_link_libraries(eh_proto_v2 PUBLIC msg_codec)
endif()
if(CONFIG_ESP_HOSTED_CP_RPC_CODEC_NANOPB)
    target_link_libraries(eh_proto_v2 PUBLIC nanopb)
endif()

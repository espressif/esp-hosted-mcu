# SPDX-License-Identifier: Apache-2.0
#
# msg_codec: the protobuf runtimes, one component.
#   protobuf-c  always: the host, RPC V1, and RPC V2 on a protobuf-c CP
#   nanopb      RPC V2 on a CP built with CONFIG_ESP_HOSTED_CP_RPC_CODEC_NANOPB
#
# Other components link msg_codec and include "msg_codec.h". Only generated code
# includes a runtime header, through the include paths below. The linker takes
# only the objects that code references, so a runtime nobody calls adds no flash.

add_library(msg_codec STATIC
    "protobuf-c/protobuf-c/protobuf-c.c"
)

target_include_directories(msg_codec
    PUBLIC
        "include"       # "msg_codec.h"
        "protobuf-c"    # <protobuf-c/protobuf-c.h>, for gen_v1.h and gen_v2.h
)

if(CONFIG_ESP_HOSTED_CP_RPC_CODEC_NANOPB)
    target_sources(msg_codec PRIVATE
        "nanopb/pb_common.c"
        "nanopb/pb_decode.c"
        "nanopb/pb_encode.c"
    )
    target_include_directories(msg_codec PUBLIC "nanopb")   # <pb.h>, for gen_v2_npb.h
    # PB_FIELD_32BIT and PB_ENABLE_MALLOC change struct layouts in pb.h, so every
    # user of pb.h must see the same values.
    target_compile_definitions(msg_codec PUBLIC MSG_CODEC_NANOPB=1 PB_FIELD_32BIT PB_ENABLE_MALLOC)
endif()

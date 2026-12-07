# Common components root

add_subdirectory(eh_common ${CMAKE_BINARY_DIR}/eh_common)
add_subdirectory(eh_frame ${CMAKE_BINARY_DIR}/eh_frame)
add_subdirectory(eh_mempool ${CMAKE_BINARY_DIR}/eh_mempool)
add_subdirectory(eh_tlv ${CMAKE_BINARY_DIR}/eh_tlv)

# Serializers (pure CMake)
add_subdirectory(serializers/eh_proto_v1 ${CMAKE_BINARY_DIR}/eh_proto_v1)
add_subdirectory(serializers/eh_proto_v2 ${CMAKE_BINARY_DIR}/eh_proto_v2)
# Built only when something links it (V1, the host, or a protobuf-c V2 CP).
add_subdirectory(serializers/third_party/msg_codec ${CMAKE_BINARY_DIR}/msg_codec EXCLUDE_FROM_ALL)
if(CONFIG_ESP_HOSTED_CP_RPC_CODEC_NANOPB)
    add_subdirectory(serializers/third_party/nanopb ${CMAKE_BINARY_DIR}/nanopb)
endif()

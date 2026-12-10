# msg_codec — Design Notes

## Role

`msg_codec` owns the two protobuf runtimes. Every RPC and event layer reaches them
through it.

```
msg_codec                       one component, one header: msg_codec.h
├── protobuf-c   (submodule)    the host, RPC V1, and RPC V2 on a protobuf-c CP
└── nanopb       (submodule)    RPC V2 on a CP built with the nanopb codec
```

| Runtime | Compiled when | Generated code that uses it |
|---|---|---|
| protobuf-c | always | `eh_proto_v1` `gen_v1.*`, `eh_proto_v2` `gen_v2.*` |
| nanopb | `CONFIG_ESP_HOSTED_CP_RPC_CODEC_NANOPB=y` (CP only) | `eh_proto_v2` `gen_v2_npb.*` |

The linker takes only the objects that code references, so a runtime that no code
calls adds no flash (a nanopb CP links no protobuf-c object). The host always uses
protobuf-c.

## Abstraction rule (mandatory)

Hand-written code includes only `msg_codec.h`. It never includes
`<protobuf-c/protobuf-c.h>`, `pb.h`, `pb_encode.h` or `pb_decode.h`. No other
component builds a runtime source or adds a runtime directory to its include paths.

Generated code is the exception: the generators write `#include
<protobuf-c/protobuf-c.h>` and `#include <pb.h>`. Those includes resolve through the
paths that msg_codec exports.

## Why

- One upgrade point: a runtime version changes in msg_codec only.
- One config point: the CP codec choice adds nanopb here. No other CMake file names
  a runtime.
- One owner of the include paths and of the nanopb defines.

## Exported include paths

| Path in msg_codec/ | Included as | By |
|---|---|---|
| `include/` | `"msg_codec.h"` | hand-written code |
| `protobuf-c/` | `<protobuf-c/protobuf-c.h>` | `gen_v1.h`, `gen_v2.h` |
| `nanopb/` (nanopb builds) | `<pb.h>` | `gen_v2_npb.h` |

## nanopb defines

`PB_FIELD_32BIT` and `PB_ENABLE_MALLOC` change struct layouts in `pb.h`. msg_codec
sets them PUBLIC, together with `MSG_CODEC_NANOPB=1`, so every user of `pb.h` sees the
same values. A test that compiles the nanopb sources itself sets the same three
(see `tests/unit/eh_cp_npb_evt`).

## CMake dependency

Link the target: `target_link_libraries(<lib> PUBLIC msg_codec)`. `eh_proto_v1` and
`eh_proto_v2` do this; RPC code gets msg_codec through them.

## Versions

| Submodule | Pinned at | Generator for the committed code |
|---|---|---|
| protobuf-c | `v1.4.1` | `protoc-gen-c` 1.5.2 (see `common/serializers/README.md`) |
| nanopb | `2de40e3` (0.4.9 + 146 commits) | the same checkout (`nanopb-1.0.0-dev`) |

nanopb is pinned to a master commit, not to the latest release (`nanopb-0.4.9.3`).
Master has `pb_decode` fixes that the release lacks: a leak when a fixed-count array
is decoded again (`f75f760`), rejection of truncated callback streams (`57ada72`), and
merging of repeated pointer submessages (`b9f6f34`). The RPC V2 options use pointer
fields. The 0.4.9.3 generator makes the same `gen_v2_npb.*`, apart from the version
comment and one union tag name. Move to the next release that has these fixes.

After a nanopb update, regenerate `gen_v2_npb.*` with `build_proto.sh`: the runtime
and the generated code must come from the same version.

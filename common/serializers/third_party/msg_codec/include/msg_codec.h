/*
 * SPDX-FileCopyrightText: 2025-2026 Espressif Systems (Shanghai) CO LTD
 * SPDX-License-Identifier: Apache-2.0
 *
 * msg_codec.h: the one header that hand-written code includes for the protobuf
 * runtimes. protobuf-c is always present; nanopb only in a CP built with the
 * nanopb RPC V2 codec (MSG_CODEC_NANOPB, set by msg_codec's CMake).
 * Generated code (gen_v1.h, gen_v2.h, gen_v2_npb.h) includes the runtime header
 * itself; msg_codec exports that include path. See DESIGN_NOTES.md.
 */

#pragma once

#include <protobuf-c/protobuf-c.h>

#ifdef MSG_CODEC_NANOPB
#include <pb.h>
#include <pb_decode.h>
#include <pb_encode.h>
#endif

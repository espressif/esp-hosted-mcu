/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* RPC V2 message ids from the generated code of the selected codec.
 * EH_RPC_ID(Event_StaScanDone) is the rpc_v2.proto id of that message. */

#ifndef EH_CP_RPC_IDS_H
#define EH_CP_RPC_IDS_H

#include "eh_cp_master_config.h"

#if EH_CP_RPC_CODEC_NANOPB
#include "gen_v2_npb.h"
#define EH_RPC_ID(name) npb_RpcId_##name
#else
#include "gen_v2.h"
#define EH_RPC_ID(name) RPC_ID__##name
#endif

#endif

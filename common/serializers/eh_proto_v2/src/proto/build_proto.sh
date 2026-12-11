#!/usr/bin/env bash
set -euo pipefail
# Needs protoc + protoc-gen-c from protobuf-c 1.5.2 (the version the committed files use).
# nanopb output needs the nanopb submodule (NANOPB_DIR, default
# third_party/msg_codec/nanopb) and a python with nanopb's generator
# requirements (NANOPB_PYTHON, default python3). One-time setup:
#   python3 -m venv ~/.venv/nanopb
#   ~/.venv/nanopb/bin/pip install -r common/serializers/third_party/msg_codec/nanopb/requirements.txt
#   NANOPB_PYTHON=~/.venv/nanopb/bin/python bash build_proto.sh

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROTO_FILE="${SCRIPT_DIR}/rpc_v2.proto"

ROOT_DIR="$(cd "${SCRIPT_DIR}/../.." && pwd)"

OUT_H="${ROOT_DIR}/include/gen_v2.h"
OUT_C="${ROOT_DIR}/src/gen_v2.c"
OUT_NPB_H="${ROOT_DIR}/include/gen_v2_npb.h"
OUT_NPB_C="${ROOT_DIR}/src/gen_v2_npb.c"
NANOPB_DIR="${NANOPB_DIR:-${ROOT_DIR}/../third_party/msg_codec/nanopb}"
NANOPB_PYTHON="${NANOPB_PYTHON:-python3}"

TMP_DIR="$(mktemp -d)"

cleanup() {
    rm -rf "${TMP_DIR}"
}
trap cleanup EXIT

if ! command -v protoc >/dev/null 2>&1; then
    echo "Please install protobuf"
    exit 1
fi

if ! command -v protoc-gen-c >/dev/null 2>&1; then
    echo "Please install protobuf-c"
    exit 1
fi

echo "Generating protobuf sources..."

protoc \
    -I"${SCRIPT_DIR}" \
    --c_out="${TMP_DIR}" \
    "${PROTO_FILE}"

GEN_H="${TMP_DIR}/rpc_v2.pb-c.h"
GEN_C="${TMP_DIR}/rpc_v2.pb-c.c"

if [[ ! -f "${GEN_H}" || ! -f "${GEN_C}" ]]; then
    echo "Generated files missing"
    exit 1
fi

mkdir -p "$(dirname "${OUT_H}")"
mkdir -p "$(dirname "${OUT_C}")"

mv -f "${GEN_H}" "${OUT_H}"
mv -f "${GEN_C}" "${OUT_C}"

# Rewrite include to match the renamed header.
sed -i.bak \
    -e 's|#include "rpc_v2.pb-c.h"|#include "gen_v2.h"|' \
    "${OUT_C}"
rm -f "${OUT_C}.bak"

echo "Generating nanopb sources..."

if ! "${NANOPB_PYTHON}" -c "import google.protobuf" >/dev/null 2>&1; then
    echo "${NANOPB_PYTHON} lacks the protobuf package; install ${NANOPB_DIR}/requirements.txt (see top of this script)"
    exit 1
fi

"${NANOPB_PYTHON}" "${NANOPB_DIR}/generator/nanopb_generator.py" \
    -q -f "${SCRIPT_DIR}/rpc_v2.options" \
    -I "${SCRIPT_DIR}" -D "${TMP_DIR}" \
    "${PROTO_FILE}"

# Drop the "canonical name" aliases (#define Rpc npb_Rpc, ...): they would
# rename the protobuf-c types in any file that sees both headers.
sed -e '/^\/\* Mapping from canonical names/,/^$/d' \
    -e 's|PB_RPC_V2_PB_H_INCLUDED|PB_GEN_V2_NPB_H_INCLUDED|' \
    "${TMP_DIR}/rpc_v2.pb.h" > "${OUT_NPB_H}"
sed -e 's|#include "rpc_v2.pb.h"|#include "gen_v2_npb.h"|' \
    "${TMP_DIR}/rpc_v2.pb.c" > "${OUT_NPB_C}"

python3 "${SCRIPT_DIR}/gen_rpc_id_names.py"

echo "Generated successfully:"
echo "  ${OUT_H}"
echo "  ${OUT_C}"
echo "  ${OUT_NPB_H}"
echo "  ${OUT_NPB_C}"
echo "  ${ROOT_DIR}/src/gen_v2_names.c"
echo "  ${ROOT_DIR}/include/gen_v2_names.h"

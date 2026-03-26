#!/usr/bin/env bash
set -euo pipefail

CONTAINER_NAME="${1:-rabbitmq}"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

bash "${SCRIPT_DIR}/migrate_lane_topology.sh" "${CONTAINER_NAME}" normal
bash "${SCRIPT_DIR}/migrate_lane_topology.sh" "${CONTAINER_NAME}" fast
bash "${SCRIPT_DIR}/migrate_lane_topology.sh" "${CONTAINER_NAME}" heavy

echo "[migrate_layered_topology] All lanes migrated successfully"

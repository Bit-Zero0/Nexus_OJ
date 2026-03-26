#!/usr/bin/env bash
set -euo pipefail

CONTAINER_NAME="${1:-rabbitmq}"
LANE="${2:?usage: migrate_lane_topology.sh <container> <normal|fast|heavy>}"
VHOST="${RABBITMQ_VHOST:-/}"

case "${LANE}" in
  normal)
    MAIN_EXCHANGE="nexus_exchange"
    MAIN_QUEUE="judge_tasks"
    MAIN_ROUTING_KEY="judge_tasks"
    RETRY_EXCHANGE="nexus_judge_retry"
    RETRY_QUEUE="judge_tasks_retry"
    RETRY_ROUTING_KEY="judge_tasks_retry"
    DLX_EXCHANGE="nexus_judge_dlx"
    DLQ_QUEUE="judge_tasks_dead"
    DLQ_ROUTING_KEY="judge_tasks_dead"
    ;;
  fast)
    MAIN_EXCHANGE="nexus_exchange"
    MAIN_QUEUE="judge_tasks_fast"
    MAIN_ROUTING_KEY="judge_tasks_fast"
    RETRY_EXCHANGE="nexus_judge_fast_retry"
    RETRY_QUEUE="judge_tasks_fast_retry"
    RETRY_ROUTING_KEY="judge_tasks_fast_retry"
    DLX_EXCHANGE="nexus_judge_fast_dlx"
    DLQ_QUEUE="judge_tasks_fast_dead"
    DLQ_ROUTING_KEY="judge_tasks_fast_dead"
    ;;
  heavy)
    MAIN_EXCHANGE="nexus_exchange"
    MAIN_QUEUE="judge_tasks_heavy"
    MAIN_ROUTING_KEY="judge_tasks_heavy"
    RETRY_EXCHANGE="nexus_judge_heavy_retry"
    RETRY_QUEUE="judge_tasks_heavy_retry"
    RETRY_ROUTING_KEY="judge_tasks_heavy_retry"
    DLX_EXCHANGE="nexus_judge_heavy_dlx"
    DLQ_QUEUE="judge_tasks_heavy_dead"
    DLQ_ROUTING_KEY="judge_tasks_heavy_dead"
    ;;
  *)
    echo "[migrate_lane_topology] unsupported lane: ${LANE}" >&2
    exit 1
    ;;
esac

die() {
  echo "[migrate_lane_topology] $*" >&2
  exit 1
}

run_admin() {
  docker exec "${CONTAINER_NAME}" rabbitmqadmin --vhost "${VHOST}" "$@"
}

echo "[migrate_lane_topology] Inspecting ${LANE} topology in container ${CONTAINER_NAME}"
QUEUE_STATE="$(run_admin list queues name messages_ready messages_unacknowledged consumers --format=tsv --quiet)"

for queue in "${MAIN_QUEUE}" "${RETRY_QUEUE}" "${DLQ_QUEUE}"; do
  line="$(printf '%s\n' "${QUEUE_STATE}" | awk -v q="${queue}" '$1 == q {print $0}')"
  if [[ -n "${line}" ]]; then
    ready="$(printf '%s\n' "${line}" | awk '{print $2}')"
    unacked="$(printf '%s\n' "${line}" | awk '{print $3}')"
    consumers="$(printf '%s\n' "${line}" | awk '{print $4}')"
    if [[ "${ready}" != "0" || "${unacked}" != "0" || "${consumers}" != "0" ]]; then
      die "queue ${queue} is not idle (ready=${ready}, unacked=${unacked}, consumers=${consumers}); aborting migration"
    fi
  fi
done

for queue in "${MAIN_QUEUE}" "${RETRY_QUEUE}" "${DLQ_QUEUE}"; do
  if printf '%s\n' "${QUEUE_STATE}" | awk -v q="${queue}" '$1 == q {found = 1} END {exit !found}'; then
    echo "[migrate_lane_topology] Deleting existing queue ${queue}"
    run_admin delete queue name="${queue}"
  fi
done

echo "[migrate_lane_topology] Declaring exchanges for ${LANE}"
run_admin declare exchange name="${MAIN_EXCHANGE}" type=direct durable=true
run_admin declare exchange name="${RETRY_EXCHANGE}" type=direct durable=true
run_admin declare exchange name="${DLX_EXCHANGE}" type=direct durable=true

echo "[migrate_lane_topology] Declaring main queue ${MAIN_QUEUE}"
run_admin declare queue \
  name="${MAIN_QUEUE}" \
  durable=true \
  arguments='{"x-dead-letter-exchange":"'"${DLX_EXCHANGE}"'","x-dead-letter-routing-key":"'"${DLQ_ROUTING_KEY}"'"}'
run_admin declare binding \
  source="${MAIN_EXCHANGE}" \
  destination_type="queue" \
  destination="${MAIN_QUEUE}" \
  routing_key="${MAIN_ROUTING_KEY}"

echo "[migrate_lane_topology] Declaring retry queue ${RETRY_QUEUE}"
run_admin declare queue \
  name="${RETRY_QUEUE}" \
  durable=true \
  arguments='{"x-dead-letter-exchange":"'"${MAIN_EXCHANGE}"'","x-dead-letter-routing-key":"'"${MAIN_ROUTING_KEY}"'"}'
run_admin declare binding \
  source="${RETRY_EXCHANGE}" \
  destination_type="queue" \
  destination="${RETRY_QUEUE}" \
  routing_key="${RETRY_ROUTING_KEY}"

echo "[migrate_lane_topology] Declaring dead queue ${DLQ_QUEUE}"
run_admin declare queue name="${DLQ_QUEUE}" durable=true
run_admin declare binding \
  source="${DLX_EXCHANGE}" \
  destination_type="queue" \
  destination="${DLQ_QUEUE}" \
  routing_key="${DLQ_ROUTING_KEY}"

echo "[migrate_lane_topology] ${LANE} migration completed successfully"

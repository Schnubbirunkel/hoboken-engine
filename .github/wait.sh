#!/bin/bash
# Waits until Windows, Linux and one of the two Macs are done. Usage: wait.sh <run id> <attempt>
# A build that ran and failed stops the release; a Mac that is still waiting for a computer does not.
set -euo pipefail
while true; do
  jobs=$(gh api "repos/$GITHUB_REPOSITORY/actions/runs/$1/attempts/$2/jobs" --jq '.jobs[] | "\(.name) \(.status) \(.conclusion) \(.steps | length)"')
  while read -r name status conclusion steps; do
    if [ "$name" != release ] && [ "$status" = completed ] && [ "$conclusion" != success ] && [ "$steps" != 0 ]; then echo "$name failed"; exit 1; fi
  done <<< "$jobs"
  mac=$(awk '$1 ~ /^mac/ && $3 == "success" { print $1; exit }' <<< "$jobs")
  if [ -n "$mac" ] && grep -q '^windows completed success' <<< "$jobs" && grep -q '^linux completed success' <<< "$jobs"; then echo "Using $mac"; echo "mac=$mac" >> "$GITHUB_OUTPUT"; exit 0; fi
  if [ -z "$mac" ] && [ "$(grep -c '^mac.* completed' <<< "$jobs")" = 2 ]; then echo "No Mac was free"; exit 1; fi
  sleep 20
done

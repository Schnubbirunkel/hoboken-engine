#!/bin/bash
# GitHub drops a job when no computer becomes free for about 15 minutes. Start such jobs again.
# Real failures stay as they are. Usage: retry.sh <run id>
set -euo pipefail
run="repos/$GITHUB_REPOSITORY/actions/runs/$1"

never_started() { # <attempt>: was there a job that no computer picked up?
  local job
  for job in $(gh api "$run/attempts/$1/jobs" --jq '.jobs[] | select(.conclusion != "success" and .conclusion != "skipped" and (.steps | length) == 0) | .id'); do
    if gh api "repos/$GITHUB_REPOSITORY/check-runs/$job/annotations" --jq '.[].message' | grep -q 'not acquired by Runner'; then return 0; fi
  done
  return 1
}

for try in 1 2 3 4 5; do
  attempt=$(gh api "$run" --jq .run_attempt)
  if ! never_started "$attempt"; then echo "Nothing to retry."; exit 0; fi
  echo "No computer was free. Try $try."
  gh api -X POST "$run/rerun-failed-jobs" >/dev/null
  until [ "$(gh api "$run" --jq '"\(.run_attempt > '"$attempt"') \(.status)"')" = "true completed" ]; do sleep 30; done
done

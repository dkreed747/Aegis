#!/usr/bin/env bash
# Every TODO(aegis-#N) must point at a real GitLab issue. CLAUDE.md requires it,
# and the tree spent 21 commits referencing two issues that did not exist.
#
# Needs a token with read access to the issues API:
#   AEGIS_GITLAB_TOKEN=<pat> scripts/check-todo-issues.sh
# CI_JOB_TOKEN does NOT grant issue reads, so CI must pass a real PAT.
# Without a token the script reports what it found and exits 0, so it stays
# usable offline.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
API="${AEGIS_GITLAB_API:-https://gitlab.bongo-barley.ts.net/api/v4}"
PROJECT="${AEGIS_GITLAB_PROJECT:-11}"
TOKEN="${AEGIS_GITLAB_TOKEN:-}"

cd "${ROOT}"

refs="$(git ls-files -- '*.cpp' '*.hpp' '*.ts' '*.tsx' '*.sh' '*.yml' '*.md' \
  | grep -vE '^(third-party|umaa-cpp)/' \
  | xargs grep -ho 'TODO(aegis-#[0-9]\+)' 2>/dev/null \
  | grep -o '[0-9]\+' | sort -un || true)"

if [ -z "${refs}" ]; then
  echo "check-todo-issues: no TODO(aegis-#N) references found"
  exit 0
fi

echo "check-todo-issues: referenced issues: $(echo "${refs}" | tr '\n' ' ')"

if [ -z "${TOKEN}" ]; then
  echo "check-todo-issues: AEGIS_GITLAB_TOKEN unset, skipping existence check" >&2
  exit 0
fi

failed=0
for n in ${refs}; do
  state="$(curl -sf -H "PRIVATE-TOKEN: ${TOKEN}" "${API}/projects/${PROJECT}/issues/${n}" \
    | sed -n 's/.*"state":"\([a-z]*\)".*/\1/p' || true)"
  if [ -z "${state}" ]; then
    echo "  aegis-#${n}: DOES NOT EXIST" >&2
    failed=1
  else
    echo "  aegis-#${n}: ${state}"
  fi
done

if [ "${failed}" -ne 0 ]; then
  echo "check-todo-issues: FAIL -- a TODO references an issue that does not exist" >&2
  exit 1
fi

echo "check-todo-issues: PASS"

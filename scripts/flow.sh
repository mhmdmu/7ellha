#!/usr/bin/env bash
# Team Git workflow for 7ellha (Linux/macOS/Git Bash). Run with no argument for a menu.
#   scripts/flow.sh start    new feature branch from an up-to-date main
#   scripts/flow.sh save     format check, then commit with the Jira key
#   scripts/flow.sh sync     bring the latest main into your branch
#   scripts/flow.sh pr       test, push and print the pull request link
#   scripts/flow.sh done     after the PR is merged: update main, delete the branch
#   scripts/flow.sh status   where am I?
# Every Git command that changes something is printed before it runs.
set -euo pipefail
cd "$(dirname "$0")/.."

die()  { echo "error: $*" >&2; exit 1; }
run()  { echo "+ $*"; "$@"; }
ask()  { local a; read -r -p "$1: " a || die "cancelled"; printf '%s' "$a"; }
yes_() { local a; a="$(ask "$1 [y/N]")"; [[ "$a" == [yY]* ]]; }

branch()  { git symbolic-ref --quiet --short HEAD || die "detached HEAD: run 'git switch <branch>' first"; }
dirty()   { [[ -n "$(git status --porcelain)" ]]; }
merging() { git rev-parse -q --verify MERGE_HEAD >/dev/null; }
clean()   { ! dirty && ! merging || die "you have unfinished work: run 'save' first"; }

# Sets B (branch) and KEY (Jira key); refuses to work on main.
feature() {
  B="$(branch)"
  [[ "$B" =~ ^feature/(HLH-[0-9]+)- ]] || die "you are on '$B', not a feature/HLH-<n>-name branch: run 'start'"
  KEY="${BASH_REMATCH[1]}"
}

start() {
  local cur key name carry=no
  cur="$(branch)"
  if dirty || merging; then
    [[ "$cur" == main ]] && ! merging || die "you have unfinished work on '$cur': run 'save' first"
    git status --short
    yes_ "Move these uncommitted changes to the new branch?" || die "cancelled"
    carry=yes
  fi
  key="$(ask "Jira number (e.g. 12)" | tr '[:lower:]' '[:upper:]')"
  key="${key#HLH-}"
  [[ "$key" =~ ^[0-9]+$ ]] || die "that is not a Jira number"
  name="$(ask "Short name (e.g. ticket create)" | tr '[:upper:]' '[:lower:]' |
    LC_ALL=C sed -E 's/[^a-z0-9]+/-/g; s/^-+//; s/-+$//')"
  [[ -n "$name" ]] || die "the name needs English letters or digits"

  [[ "$cur" == main ]] || run git switch main
  run git fetch origin
  [[ "$(git rev-list --count origin/main..main)" == 0 ]] ||
    die "local main has commits that are not on GitHub. Ask the tech lead before going on."
  if [[ $carry == no ]]; then run git merge --ff-only origin/main; fi
  run git switch -c "feature/HLH-$key-$name"
}

save() {
  feature
  [[ -z "$(git ls-files -u)" ]] || die "merge conflicts left: fix the files, 'git add' them, then run 'save'"
  dirty || merging || { echo "Nothing to save."; return; }

  if command -v clang-format >/dev/null; then
    if ! bash scripts/dev.sh check-format >/dev/null 2>&1; then
      git diff --cached --quiet || die "formatting needed: run 'scripts/dev.sh format', then 'git add' again"
      yes_ "Code is not formatted. Format it now?" && run bash scripts/dev.sh format
    fi
  else
    echo "note: clang-format is not installed; CI will still check formatting."
  fi

  if git diff --cached --quiet; then
    git status --short
    if dirty; then
      yes_ "Commit ALL the files above?" || die "cancelled: 'git add' the files you want, then run 'save'"
      run git add -A
    fi
  else
    echo "Committing only what you already staged:"
    git diff --cached --name-status
  fi

  local check
  check="$(git diff --cached --check || true)"
  [[ "$check" != *"conflict marker"* ]] || die "conflict markers are still in the files"

  local msg
  msg="$(ask "What changed? ($KEY: ...)")"
  msg="${msg#"$KEY: "}"
  [[ -n "${msg// /}" ]] || die "the message cannot be empty"
  run git commit -m "$KEY: $msg"
}

sync_() {
  feature
  clean
  run git fetch origin
  run git merge --no-edit origin/main || {
    echo
    echo "Conflicts. Fix the files listed above, 'git add' them, then run 'save'."
    echo "To give up and go back: git merge --abort"
    exit 1
  }
}

pr() {
  feature
  clean
  run git fetch origin
  [[ "$(git rev-list --count origin/main..HEAD)" != 0 ]] || die "no commits yet: run 'save' first"
  if ! command -v cmake >/dev/null; then
    echo "note: cmake is not on PATH, skipping local tests; check CI on the PR."
  elif yes_ "Run the tests first? (recommended)"; then
    run bash scripts/dev.sh test || die "tests failed, nothing was pushed"
  fi
  run git push -u origin HEAD

  local url
  url="$(git remote get-url origin)"
  url="${url%.git}"
  url="$(printf '%s' "$url" | sed -E 's#^(ssh://)?git@github\.com[:/]#https://github.com/#')"
  echo
  echo "Open the pull request: $url/compare/main...$B?expand=1"
}

finish() {
  feature
  clean
  run git fetch origin
  git merge-base --is-ancestor "$B" origin/main ||
    die "'$B' is not merged into main yet (merge the PR with 'Create a merge commit')"
  run git switch main
  run git merge --ff-only origin/main
  run git branch -d "$B"
}

status() {
  echo "Branch: $(branch)"
  git status --short
  echo "Commits not in main (as of your last fetch):"
  git log --oneline origin/main..HEAD
}

cmd="${1:-}"
if [[ -z "$cmd" ]]; then
  echo "7ellha Git flow (on '$(branch)')"
  echo "  1) start    2) save    3) sync    4) pr    5) done    6) status    q) quit"
  cmd="$(ask "Choose")"
fi
case "$cmd" in
  1 | start) start ;;
  2 | save) save ;;
  3 | sync) sync_ ;;
  4 | pr) pr ;;
  5 | done) finish ;;
  6 | status) status ;;
  q | quit) ;;
  *) sed -n '2,9p' "scripts/flow.sh" | sed 's/^# \{0,1\}//'; exit 2 ;;
esac

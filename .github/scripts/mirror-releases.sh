#!/usr/bin/env bash
# Mirror tags and releases (notes and files) from upstream into this fork.
# Safe to re-run: it adds what is missing, refreshes files that upstream has
# replaced, and never deletes anything, so the fork keeps what upstream removes.
#
# Run it from the workflow, not with a personal token: releases made with the
# workflow's own token don't start desktop-installer.yml, which would rebuild
# the installers and overwrite upstream's originals on the release.
set -euo pipefail

UPSTREAM="${UPSTREAM:-furey/freetvbox}"
FORK="${FORK:-relaywren/freetvbox}"
UPSTREAM_GIT="${UPSTREAM_GIT:-https://github.com/$UPSTREAM.git}"
# Where tags are pushed. The workflow points this at SSH when MIRROR_DEPLOY_KEY is
# set, because its own token can't push a tag whose workflows differ from main's.
TAG_REMOTE="${TAG_REMOTE:-origin}"
WORK="${WORK:-$(mktemp -d)}"
problems=0

warn() { echo "::warning::$*"; problems=$((problems + 1)); }

# One line per file: name, size, digest
assets() {
  gh api --paginate "repos/$1/releases/$2/assets?per_page=100" \
    --jq '.[] | [.name, (.size | tostring), (.digest // "")] | @tsv' | LC_ALL=C sort
}

fork_release_id() { gh api "repos/$FORK/releases/tags/$1" --jq .id 2>/dev/null; }

mirror_tags() {
  local tag on_fork
  git fetch --quiet "$UPSTREAM_GIT" '+refs/tags/*:refs/upstream-tags/*' || return 1
  on_fork=$(git ls-remote --tags origin) || return 1
  while read -r tag; do
    grep -qE "refs/tags/${tag//./\\.}\$" <<<"$on_fork" && continue
    if git push --quiet "$TAG_REMOTE" "refs/upstream-tags/$tag:refs/tags/$tag"; then
      echo "tag $tag: added"
    else
      warn "tag $tag could not be pushed. If upstream changed its workflows, add the MIRROR_DEPLOY_KEY secret or press Sync fork, then run this again."
    fi
  done < <(git for-each-ref --format='%(refname:lstrip=2)' refs/upstream-tags)
}

mirror_release() {
  local tag=$1 id=$2 prerelease=$3 latest=$4 dir="$WORK/$1" fork_id wanted have missing name
  local flags=() patterns=() files=()
  mkdir -p "$dir/files"
  wanted=$(assets "$UPSTREAM" "$id") || return 1

  if ! fork_id=$(fork_release_id "$tag"); then
    gh api "repos/$UPSTREAM/releases/$id" --jq '.body // ""' > "$dir/notes.md" || return 1
    name=$(gh api "repos/$UPSTREAM/releases/$id" --jq '.name // ""') || return 1
    [ "$prerelease" = true ] && flags+=(--prerelease)
    flags+=("--latest=$([ "$tag" = "$latest" ] && echo true || echo false)")
    gh release create "$tag" -R "$FORK" --verify-tag --title "${name:-$tag}" \
      --notes-file "$dir/notes.md" "${flags[@]}" || return 1
    fork_id=$(fork_release_id "$tag") || return 1
    echo "$tag: release added"
  elif [ "$(gh api "repos/$FORK/releases/$fork_id" --jq .prerelease)" != "$prerelease" ]; then
    # Upstream promotes a pre-release to a full release once it's ready.
    gh release edit "$tag" -R "$FORK" "--prerelease=$prerelease" >/dev/null || return 1
    echo "$tag: pre-release label set to $prerelease"
  fi

  have=$(assets "$FORK" "$fork_id") || return 1
  missing=$(LC_ALL=C comm -23 <(printf '%s\n' "$wanted") <(printf '%s\n' "$have"))
  if [ -z "$missing" ]; then echo "$tag: up to date"; return 0; fi
  while IFS=$'\t' read -r name _; do
    patterns+=(-p "$name"); files+=("$dir/files/$name")
  done <<<"$missing"
  gh release download "$tag" -R "$UPSTREAM" -D "$dir/files" --clobber "${patterns[@]}" || return 1
  gh release upload "$tag" -R "$FORK" --clobber "${files[@]}" || return 1
  rm -rf "$dir/files"

  # GitHub works out the size and digest on both sides, so matching lines mean identical files.
  have=$(assets "$FORK" "$fork_id") || return 1
  missing=$(LC_ALL=C comm -23 <(printf '%s\n' "$wanted") <(printf '%s\n' "$have"))
  [ -z "$missing" ] || { echo "$tag: still differs:"; echo "$missing"; return 1; }
  echo "$tag: ${#files[@]} file(s) copied and verified"
}

main() {
  local latest releases tag id prerelease
  mirror_tags || warn "tags could not be read"
  latest=$(gh api "repos/$UPSTREAM/releases/latest" --jq .tag_name 2>/dev/null) || latest=
  releases=$(gh api --paginate "repos/$UPSTREAM/releases?per_page=100" \
    --jq '.[] | select(.draft | not) | [.tag_name, (.id | tostring), (.prerelease | tostring)] | @tsv')
  while IFS=$'\t' read -r tag id prerelease; do
    [ -n "$tag" ] || continue
    mirror_release "$tag" "$id" "$prerelease" "$latest" </dev/null || warn "release $tag was not fully mirrored"
  done < <(tac <<<"$releases")
  if [ -n "$latest" ] && fork_release_id "$latest" >/dev/null &&
    [ "$(gh api "repos/$FORK/releases/latest" --jq .tag_name 2>/dev/null)" != "$latest" ]; then
    gh release edit "$latest" -R "$FORK" --latest >/dev/null || warn "could not mark $latest as Latest"
  fi
  [ "$problems" -eq 0 ] || { echo "Finished with $problems problem(s)."; exit 1; }
  echo "Everything matches upstream."
}

main

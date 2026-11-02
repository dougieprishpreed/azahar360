#!/usr/bin/env bash
set -euo pipefail

verify_only=false
scratch_git_self_test=false
case "${1:-}" in
    --verify-only) verify_only=true ;;
    --scratch-git-self-test) scratch_git_self_test=true ;;
    "") ;;
    *)
        echo "Unknown argument: $1" >&2
        exit 2
        ;;
esac

root="$(cd "$(dirname "$0")/../.." && pwd)"
azahar="$root/external/azahar"
pin="e3c916e41a36ae19f7daa8a98e05492873944071"
patch_dir="$root/patches/azahar"

scratch_git() {
    local scratch="$1"
    shift
    (
        unset GIT_DIR GIT_WORK_TREE GIT_INDEX_FILE GIT_OBJECT_DIRECTORY
        unset GIT_ALTERNATE_OBJECT_DIRECTORIES GIT_COMMON_DIR
        export GIT_CEILING_DIRECTORIES="$(dirname "$scratch")"
        git -C "$scratch" "$@"
    )
}

if [[ "$scratch_git_self_test" == true ]]; then
    test_root="$root/build/prepare-azahar-scratch-test-$$-$(date +%s)"
    scratch="$test_root/repos/top"
    mkdir -p "$scratch"
    printf 'old\n' >"$scratch/tracked.txt"
    patch_file="$test_root/change.patch"
    cat >"$patch_file" <<'EOF'
diff --git a/tracked.txt b/tracked.txt
--- a/tracked.txt
+++ b/tracked.txt
@@ -1 +1 @@
-old
+new
EOF
    scratch_git "$scratch" apply --whitespace=error-all "$patch_file"
    [[ "$(cat "$scratch/tracked.txt")" == new ]] || {
        echo "scratch-git self-test did not apply into scratch" >&2
        exit 1
    }
    numstat="$(scratch_git "$scratch" apply --numstat "$patch_file")"
    [[ "$numstat" == *$'\ttracked.txt' ]] || {
        echo "scratch-git self-test numstat was empty or wrong: $numstat" >&2
        exit 1
    }
    echo "scratch-git self-test: PASS numstat=$numstat"
    exit 0
fi

[[ -e "$azahar/.git" ]] || {
    echo "Azahar is not initialized at $azahar" >&2
    exit 1
}

head="$(git -C "$azahar" rev-parse HEAD)"
[[ "$head" == "$pin" ]] || {
    echo "Azahar HEAD is $head; expected $pin" >&2
    exit 1
}

mapfile -t gitlinks < <(
    git -C "$azahar" ls-tree -r HEAD -- externals dist/compatibility_list |
        awk -F '\t' '$1 ~ /^160000 commit / { print $1 "\t" $2 }'
)
(( ${#gitlinks[@]} > 0 )) || {
    echo "No Azahar submodule gitlinks were found" >&2
    exit 1
}

repository_paths=("")
repository_commits=("$head")
for record in "${gitlinks[@]}"; do
    left="${record%%$'\t'*}"
    relative="${record#*$'\t'}"
    expected="${left#160000 commit }"
    module="$azahar/$relative"
    [[ -e "$module/.git" ]] || {
        echo "Azahar submodule $relative is not initialized" >&2
        exit 1
    }
    actual="$(git -C "$module" rev-parse HEAD)"
    [[ "$actual" == "$expected" ]] || {
        echo "Azahar submodule $relative is $actual; expected $expected" >&2
        exit 1
    }
    repository_paths+=("$relative")
    repository_commits+=("$expected")
done

mapfile -t patch_files < <(
    find "$patch_dir" -type f -name '*.patch' -print | LC_ALL=C sort
)
(( ${#patch_files[@]} > 0 )) || {
    echo "No Azahar patches found in $patch_dir" >&2
    exit 1
}

patch_relatives=()
patch_owners=()
for patch in "${patch_files[@]}"; do
    relative="${patch#"$patch_dir/"}"
    owner=""
    for repository in "${repository_paths[@]}"; do
        if [[ -n "$repository" && "$relative" == "$repository/"* &&
              ${#repository} -gt ${#owner} ]]; then
            owner="$repository"
        fi
    done
    patch_relatives+=("$relative")
    patch_owners+=("$owner")
done

repository_key() {
    if [[ -n "$1" ]]; then
        printf '%s' "${1//\//__}"
    else
        printf 'top'
    fi
}

check_root="$root/build/azahar-patch-check"
case "$check_root" in
    "$root/build/"*) ;;
    *) echo "Unexpected patch-check path: $check_root" >&2; exit 1 ;;
esac
rm -rf "$check_root"
mkdir -p "$check_root/repos"

declare -A expected_by_repository
for index in "${!repository_paths[@]}"; do
    relative="${repository_paths[$index]}"
    state_key="$(repository_key "$relative")"
    check_path="$check_root/repos/$state_key"
    repository="$azahar${relative:+/$relative}"
    mkdir -p "$check_path"
    git -c filter.lfs.process= -c filter.lfs.smudge= \
        -c filter.lfs.required=false -C "$repository" archive --format=tar HEAD |
        tar -xf - -C "$check_path"

    expected=()
    for patch_index in "${!patch_files[@]}"; do
        [[ "${patch_owners[$patch_index]}" == "$relative" ]] || continue
        patch="${patch_files[$patch_index]}"
        scratch_git "$check_path" apply --whitespace=error-all "$patch" || {
            echo "Patch ${patch_relatives[$patch_index]} does not apply to ${relative:-external/azahar}" >&2
            exit 1
        }
        numstat_output="$(scratch_git "$check_path" apply --numstat "$patch")" || {
            echo "Could not inspect patch ${patch_relatives[$patch_index]}" >&2
            exit 1
        }
        [[ -n "$numstat_output" ]] || {
            echo "Patch ${patch_relatives[$patch_index]} produced no changed-path statistics" >&2
            exit 1
        }
        while IFS= read -r line; do
            [[ -n "$line" ]] || continue
            path="${line##*$'\t'}"
            [[ -n "$path" ]] || {
                echo "Could not inspect patch ${patch_relatives[$patch_index]}" >&2
                exit 1
            }
            expected+=("$path")
        done <<<"$numstat_output"
    done
    expected_by_repository["$state_key"]="$(
        printf '%s\n' "${expected[@]}" | sed '/^$/d' | LC_ALL=C sort -u
    )"
done

repository_state_matches() {
    local relative="$1"
    local check_path="$2"
    local repository="$azahar${relative:+/$relative}"
    local state_key
    local actual_file
    local expected_file
    state_key="$(repository_key "$relative")"
    actual_file="$check_root/state-$state_key.actual"
    expected_file="$check_root/state-$state_key.expected"

    (
        git -C "$repository" diff --name-only --ignore-submodules=all HEAD --
        git -C "$repository" ls-files --others --exclude-standard
    ) | sed '/^$/d' | LC_ALL=C sort -u >"$actual_file"
    printf '%s\n' "${expected_by_repository[$state_key]-}" |
        sed '/^$/d' | LC_ALL=C sort -u >"$expected_file"
    cmp -s "$actual_file" "$expected_file" || return 1

    while IFS= read -r path; do
        [[ -n "$path" ]] || continue
        actual_path="$repository/$path"
        expected_path="$check_path/$path"
        if [[ ! -e "$actual_path" && ! -e "$expected_path" ]]; then
            continue
        fi
        [[ -f "$actual_path" && -f "$expected_path" ]] || return 1
        cmp -s "$actual_path" "$expected_path" || return 1
    done <"$expected_file"
}

all_applied=true
repositories_to_apply=()
invalid_repositories=()
for relative in "${repository_paths[@]}"; do
    state_key="$(repository_key "$relative")"
    repository="$azahar${relative:+/$relative}"
    changed="$(
        {
            git -C "$repository" diff --name-only --ignore-submodules=all HEAD --
            git -C "$repository" ls-files --others --exclude-standard
        } | sed '/^$/d'
    )"
    if ! repository_state_matches "$relative" "$check_root/repos/$state_key"; then
        all_applied=false
        if [[ -z "$changed" ]]; then
            repositories_to_apply+=("$relative")
        else
            invalid_repositories+=("$relative")
        fi
    fi
done

if [[ "$all_applied" == false ]]; then
    (( ${#invalid_repositories[@]} == 0 )) || {
        echo "Azahar has changes outside the complete patch queue in: ${invalid_repositories[*]}" >&2
        exit 1
    }
    [[ "$verify_only" == false ]] || {
        echo "The reviewed patch queue is not applied to: ${repositories_to_apply[*]}" >&2
        exit 1
    }
    for patch_index in "${!patch_files[@]}"; do
        owner="${patch_owners[$patch_index]}"
        should_apply=false
        for relative in "${repositories_to_apply[@]}"; do
            [[ "$relative" == "$owner" ]] && should_apply=true
        done
        [[ "$should_apply" == true ]] || continue
        repository="$azahar${owner:+/$owner}"
        git -C "$repository" apply --whitespace=error-all "${patch_files[$patch_index]}"
        echo "applied: ${patch_relatives[$patch_index]}"
    done
    for relative in "${repository_paths[@]}"; do
        state_key="$(repository_key "$relative")"
        repository_state_matches "$relative" "$check_root/repos/$state_key" || {
            echo "Post-apply mismatch for ${relative:-external/azahar}" >&2
            exit 1
        }
    done
else
    for relative in "${patch_relatives[@]}"; do
        echo "already applied: $relative"
    done
fi

if [[ "$verify_only" == true ]]; then
    status="$check_root/provenance.md"
else
    status="$root/docs/evidence/azahar-submodules.md"
    mkdir -p "$(dirname "$status")"
fi
{
    echo "# Azahar Patch-Queue Provenance"
    echo
    echo "- Azahar pin: \`$pin\`"
    echo "- Verified initialized repositories: \`${#repository_paths[@]}\`"
    echo "- Each initialized submodule HEAD was compared with its recorded gitlink."
    echo "- Every queue patch was applied to a clean archive of its owning repository before comparison."
    echo
    echo "## Repositories"
    echo
    echo "| Path | Commit |"
    echo "|---|---|"
    for index in "${!repository_paths[@]}"; do
        relative="${repository_paths[$index]}"
        [[ -n "$relative" ]] || relative=external/azahar
        echo "| \`$relative\` | \`${repository_commits[$index]}\` |"
    done
    echo
    echo "## Patch Queue"
    echo
    echo "| Patch | Target | SHA-256 |"
    echo "|---|---|---|"
    for patch_index in "${!patch_files[@]}"; do
        owner="${patch_owners[$patch_index]}"
        target="$owner"
        [[ -n "$target" ]] || target=external/azahar
        hash="$(sha256sum "${patch_files[$patch_index]}" | awk '{print $1}')"
        echo "| \`${patch_relatives[$patch_index]}\` | \`$target\` | \`$hash\` |"
    done
} >"$status"

echo "verified $head, ${#gitlinks[@]} declared submodule gitlinks, and ${#patch_files[@]} queued patches"
if [[ "$verify_only" == true ]]; then
    echo "provenance: $status"
fi

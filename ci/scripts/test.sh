#! /bin/bash

builddir="$1"
tests="$2"

if [[ -z "$builddir" || -z "$tests" ]]; then
  echo "Usage: test.sh <build_directory> <test_name>"
  exit 1
fi

set -eux

_jobs=$(nproc || sysctl -n hw.ncpu)
jobs="${FDO_CI_CONCURRENT:-$_jobs}"

timeout="${TIMEOUT_FACTOR:="2"}"
validate="${EXTRA_VALIDATE_ARGS:=""}"
parent="${CI_PROJECT_DIR:-$(pwd)}"

# Put the runtime dir inside CI_PROJECT_DIR or in /tmp if we are running locally
export XDG_RUNTIME_DIR="$(mktemp -p "${CI_PROJECT_DIR:-/tmp}" -d xdg-runtime-XXXXXX)"
echo "-> Running $tests"

# Disable all cpu extensions post AVX to match what valgrind supports
# https://github.com/openssl/openssl/blob/master/NOTES-VALGRIND.md
export OPENSSL_ia32cap=":0"

# Force Software rendering for GL and Vulkan so the tests run locally
# like they would do in the CI.
export LIBGL_ALWAYS_SOFTWARE="true"
# Select lavapipe by manifest name, its path and suffix differ between distros
unset VK_ICD_FILENAMES VK_DRIVER_FILES
export VK_LOADER_DRIVERS_SELECT="lvp*"

if test "x$CI_PROJECT_NAME" = "xgstreamer-security"; then
  check_bugs=""
else
  check_bugs=""
  # temporarily disable while gitlab restrictions are in place
  #check_bugs="--check-bugs"
fi

ret=0
./gst-env.py \
    "--builddir=$builddir" \
    gst-validate-launcher "$tests" \
    --jobs "$jobs" \
    $check_bugs \
    --dump-on-failure \
    --mute \
    --shuffle \
    --no-display \
    --validate-generate-expectations=disabled \
    --meson-no-rebuild \
    --timeout-factor "$timeout" \
    --fail-on-testlist-change \
    -l "$parent/validate-logs/" \
    --xunit-file "$parent/validate-logs/xunit.xml" \
    $validate || ret=$?

# On the dedicated media_check runner (last part), generate a diff on failure
# or when FORCE_MEDIA_INFO_UPDATE is set
if echo "$tests" | grep -q "validate" && [ "${CI_NODE_INDEX:-}" = "${CI_NODE_TOTAL:-}" ]; then
    if [ "$ret" -ne 0 ] || [ "${FORCE_MEDIA_INFO_UPDATE:-}" = "1" ]; then
        python3 "$parent/ci/scripts/media-check-diff.py" "$builddir" || true
    fi
fi

exit $ret

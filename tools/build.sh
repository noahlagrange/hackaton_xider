#!/usr/bin/env bash
# Configure and build the application, from any directory.
#
#   ./tools/build.sh              debug build (preset "default")
#   ./tools/build.sh release      optimized build (preset "release")
#   ./tools/build.sh --test       build, then run the tests
#   ./tools/build.sh --run        build, then start the application
#   ./tools/build.sh --clean      remove the build directory first
#
# Options can be combined: ./tools/build.sh --clean --test --run
# JOBS=4 ./tools/build.sh limits the number of parallel compilations.
set -euo pipefail

cd "$(dirname "$0")/.."

preset=default
clean=0
test=0
run=0

for arg in "$@"; do
	case "$arg" in
	default | release) preset="$arg" ;;
	--test) test=1 ;;
	--run) run=1 ;;
	--clean) clean=1 ;;
	-h | --help)
		sed -n '2,11p' "$0" | sed 's/^# \{0,1\}//'
		exit 0
		;;
	*)
		echo "Unknown option: $arg (see --help)" >&2
		exit 2
		;;
	esac
done

jobs="${JOBS:-$(nproc 2>/dev/null || echo 4)}"

# Use the LunarG Vulkan SDK (tarball extracted under ~/vulkan/<version>) when
# it is not already set up in this shell. The newest version wins.
if [[ -z "${VULKAN_SDK:-}" ]]; then
	sdk_env="$(ls -d "$HOME"/vulkan/*/setup-env.sh 2>/dev/null | sort -V | tail -1 || true)"
	if [[ -n "$sdk_env" ]]; then
		# The SDK script reads "$1" unguarded: source it without nounset.
		set +u
		# shellcheck disable=SC1090
		source "$sdk_env"
		set -u
		echo "==> Vulkan SDK: $VULKAN_SDK"
	fi
fi

# Check the prerequisites so a missing package gives a clear message instead
# of a CMake error after several minutes of downloads.
missing=()
command -v cmake >/dev/null || missing+=("cmake")
command -v c++ >/dev/null || missing+=("build-essential (C++ compiler)")
if ! python3 -c 'import sysconfig, os, sys; sys.exit(not os.path.exists(os.path.join(sysconfig.get_paths()["include"], "Python.h")))' 2>/dev/null; then
	missing+=("python3-dev (Python.h)")
fi
if [[ "$(uname -s)" == "Linux" && ! -f /usr/include/vulkan/vulkan.h && -z "${VULKAN_SDK:-}" ]]; then
	missing+=("libvulkan-dev (Vulkan headers)")
fi
if ((${#missing[@]})); then
	echo "Missing prerequisites:" >&2
	printf '  - %s\n' "${missing[@]}" >&2
	echo "Install them with: ./tools/setup_hackathon.sh" >&2
	exit 1
fi

if ((clean)); then
	case "$preset" in
	default) rm -rf build ;;
	release) rm -rf build-release ;;
	esac
fi

echo "==> Configure ($preset)"
cmake --preset "$preset"

echo "==> Build ($preset, $jobs jobs)"
cmake --build --preset "$preset" --parallel "$jobs"

if ((test)); then
	if [[ "$preset" == release ]]; then
		echo "==> Tests skipped: the release preset is built without tests"
	else
		echo "==> Tests"
		ctest --preset "$preset"
	fi
fi

if ((run)); then
	echo "==> Run"
	cmake --build --preset "$preset" --target run
fi

echo "==> Done"

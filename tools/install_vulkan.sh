#!/usr/bin/env bash
# Install Vulkan for the desktop build (Ubuntu / WSL2), the way the
# getting-started README does: system packages, then the LunarG SDK tarball
# extracted in ~/vulkan/<version>, without sudo.
#
#   ./tools/install_vulkan.sh              install everything
#   ./tools/install_vulkan.sh --no-apt     skip the system packages (no sudo)
#   ./tools/install_vulkan.sh --bashrc     also load the SDK in ~/.bashrc
#
# VULKAN_VERSION=1.4.xxx.y ./tools/install_vulkan.sh picks another SDK.
# The SDK files are listed on https://vulkan.lunarg.com/sdk/home
set -euo pipefail

cd "$(dirname "$0")/.."

version="${VULKAN_VERSION:-1.4.363.1}"
sdk_root="$HOME/vulkan"
sdk_dir="$sdk_root/$version"
apt=1
bashrc=0

for arg in "$@"; do
	case "$arg" in
	--no-apt) apt=0 ;;
	--bashrc) bashrc=1 ;;
	-h | --help)
		sed -n '2,11p' "$0" | sed 's/^# \{0,1\}//'
		exit 0
		;;
	*)
		echo "Unknown option: $arg (see --help)" >&2
		exit 1
		;;
	esac
done

step() { printf '\n==> %s\n' "$*"; }

# 1. System packages: compiler, Python headers, Vulkan loader, the Mesa
#    drivers (llvmpipe under WSL) and the window-system libraries.
if [ "$apt" -eq 1 ]; then
	step "System packages (sudo)"
	sudo apt-get update
	sudo apt-get install -y build-essential cmake git curl xz-utils \
		python3 python3-dev python3-venv \
		libvulkan-dev vulkan-tools mesa-vulkan-drivers
	bash tools/install_ubuntu_dependencies.sh
fi

# 2. LunarG SDK, extracted in ~/vulkan/<version>.
if [ -f "$sdk_dir/setup-env.sh" ]; then
	step "Vulkan SDK $version already in $sdk_dir"
else
	step "Download the Vulkan SDK $version"
	mkdir -p "$sdk_root"
	tmp="$(mktemp -d)"
	trap 'rm -rf "$tmp"' EXIT

	base="https://sdk.lunarg.com/sdk/download/$version/linux"
	archive=""
	for name in "vulkansdk-linux-x86_64-$version.tar.xz" \
		"vulkansdk-linux-x86_64-$version.tar.gz"; do
		if curl -fL --retry 3 -o "$tmp/$name" "$base/$name"; then
			archive="$tmp/$name"
			break
		fi
	done
	if [ -z "$archive" ]; then
		echo "Download failed: check the version on" \
			"https://vulkan.lunarg.com/sdk/home" >&2
		exit 1
	fi

	step "Extract in $sdk_root"
	tar -xf "$archive" -C "$sdk_root"
	if [ ! -f "$sdk_dir/setup-env.sh" ]; then
		echo "setup-env.sh not found in $sdk_dir after extraction" >&2
		exit 1
	fi
fi

# 3. Load the SDK in this shell (setup-env.sh is not "set -u" safe).
set +u
# shellcheck disable=SC1091
source "$sdk_dir/setup-env.sh"
set -u

line="source $sdk_dir/setup-env.sh"
if [ "$bashrc" -eq 1 ] && ! grep -qxF "$line" "$HOME/.bashrc" 2>/dev/null; then
	step "Add the SDK to ~/.bashrc"
	echo "$line" >>"$HOME/.bashrc"
fi

# 4. Check.
step "Check"
echo "VULKAN_SDK=$VULKAN_SDK"
if command -v vulkaninfo >/dev/null; then
	vulkaninfo --summary 2>/dev/null | grep -E 'deviceName|apiVersion' ||
		echo "vulkaninfo found no device: is a Vulkan driver installed?"
fi
python3 -c 'import sysconfig, os; p = sysconfig.get_paths()["include"]; \
print("Python.h:", "ok" if os.path.exists(p + "/Python.h") else "missing (python3-dev)")'

step "Done. In a new terminal: $line"
echo "Then: ./tools/build.sh --test --run"

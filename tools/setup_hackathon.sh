#!/usr/bin/env bash
# Installs everything the desktop build needs on Ubuntu / WSL2, on top of
# tools/install_ubuntu_dependencies.sh: the Vulkan loader and headers, a
# Vulkan driver (Mesa, including the WSL "dzn" driver), the Python
# development files and the pinned clang-format.
set -euo pipefail

cd "$(dirname "$0")/.."

bash tools/install_ubuntu_dependencies.sh

sudo apt-get install -y \
  libvulkan-dev \
  vulkan-tools \
  mesa-vulkan-drivers \
  python3-dev \
  python3-venv

# clang-format 21.1.8, isolated in a venv so the system Python stays clean.
python3 -m venv .venv-tools
.venv-tools/bin/pip install --quiet 'clang-format==21.1.8'

# Format staged files on every commit.
git config core.hooksPath .githooks

echo
echo "Done. Add clang-format to PATH with:"
echo "  export PATH=\"$(pwd)/.venv-tools/bin:\$PATH\""
echo "Check Vulkan with: vulkaninfo --summary"

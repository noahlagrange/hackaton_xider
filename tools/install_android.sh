#!/usr/bin/env bash
# Install what the Android build needs (Ubuntu / WSL2): a JDK, the Android
# SDK command-line tools in ~/Android/Sdk, and the SDK packages the Gradle
# project asks for (platform 36, NDK 27.3.13750724, CMake 3.31.5). Then,
# with --build, build the APK.
#
#   ./tools/install_android.sh             install everything
#   ./tools/install_android.sh --no-apt    skip the JDK package (no sudo)
#   ./tools/install_android.sh --bashrc    also set ANDROID_HOME in ~/.bashrc
#   ./tools/install_android.sh --build     then run ./gradlew assembleDebug
#                                          and copy the APK to bat.apk
#
# ANDROID_HOME=/path picks another SDK folder. CMDLINE_TOOLS=<number> picks
# another command-line tools release (see the "Command line tools only"
# section of https://developer.android.com/studio). APK_NAME=<name> names
# the built APK <name>.apk instead of bat.apk.
set -euo pipefail

cd "$(dirname "$0")/.."
repo="$(pwd)"

sdk="${ANDROID_HOME:-$HOME/Android/Sdk}"
apk_name="${APK_NAME:-bat}"
tools_release="${CMDLINE_TOOLS:-13114758}"
apt=1
bashrc=0
build=0

# The versions set in platforms/android/app/build.gradle.kts.
packages=(
	"platform-tools"
	"platforms;android-36"
	"build-tools;36.0.0"
	"ndk;27.3.13750724"
	"cmake;3.31.5"
)

for arg in "$@"; do
	case "$arg" in
	--no-apt) apt=0 ;;
	--bashrc) bashrc=1 ;;
	--build) build=1 ;;
	-h | --help)
		sed -n '2,16p' "$0" | sed 's/^# \{0,1\}//'
		exit 0
		;;
	*)
		echo "Unknown option: $arg (see --help)" >&2
		exit 1
		;;
	esac
done

step() { printf '\n==> %s\n' "$*"; }

# 1. A JDK (Gradle 9 needs 17 or newer), plus unzip and curl.
if [ "$apt" = 1 ]; then
	step "JDK, unzip, curl (sudo apt)"
	sudo apt-get update
	if apt-cache show openjdk-21-jdk-headless >/dev/null 2>&1; then
		jdk=openjdk-21-jdk-headless
	else
		jdk=openjdk-17-jdk-headless
	fi
	sudo apt-get install -y "$jdk" unzip curl
fi

if ! command -v java >/dev/null 2>&1; then
	echo "java not found: install a JDK 17+ (or run without --no-apt)" >&2
	exit 1
fi
java -version 2>&1 | head -1

# 2. The command-line tools, in $sdk/cmdline-tools/latest (where
#    sdkmanager expects to be).
sdkmanager="$sdk/cmdline-tools/latest/bin/sdkmanager"
if [ ! -x "$sdkmanager" ]; then
	step "Android command-line tools $tools_release -> $sdk"
	tmp="$(mktemp -d)"
	trap 'rm -rf "$tmp"' EXIT
	curl -fL --retry 3 -o "$tmp/tools.zip" \
		"https://dl.google.com/android/repository/commandlinetools-linux-${tools_release}_latest.zip"
	unzip -q "$tmp/tools.zip" -d "$tmp"
	mkdir -p "$sdk/cmdline-tools"
	rm -rf "$sdk/cmdline-tools/latest"
	mv "$tmp/cmdline-tools" "$sdk/cmdline-tools/latest"
else
	step "Command-line tools already in $sdk"
fi

# 3. Licences, then the packages.
export ANDROID_HOME="$sdk"
step "Accepting the SDK licences"
yes | "$sdkmanager" --sdk_root="$sdk" --licenses >/dev/null || true
step "SDK packages: ${packages[*]}"
"$sdkmanager" --sdk_root="$sdk" "${packages[@]}"

# 4. Tell Gradle where the SDK is (local.properties is ignored by git).
step "platforms/android/local.properties"
echo "sdk.dir=$sdk" >"$repo/platforms/android/local.properties"

if [ "$bashrc" = 1 ] && ! grep -q "ANDROID_HOME=" "$HOME/.bashrc"; then
	step "ANDROID_HOME in ~/.bashrc"
	{
		echo ""
		echo "# Android SDK (tools/install_android.sh)"
		echo "export ANDROID_HOME=\"$sdk\""
		echo "export PATH=\"\$ANDROID_HOME/platform-tools:\$PATH\""
	} >>"$HOME/.bashrc"
fi

# 5. Check.
step "Check"
for package in "${packages[@]}"; do
	dir="$sdk/${package//;//}"
	if [ -d "$dir" ]; then
		echo "ok      $package"
	else
		echo "MISSING $package ($dir)"
	fi
done

if [ "$build" = 1 ]; then
	step "Building the APK (the first build takes several minutes)"
	cd "$repo/platforms/android"
	./gradlew assembleDebug
	outputs="$repo/platforms/android/app/build/outputs/apk/debug"
	cp "$outputs/app-debug.apk" "$outputs/$apk_name.apk"
	echo
	echo "APK: $outputs/$apk_name.apk"
else
	echo
	echo "Build the APK with:"
	echo "  cd platforms/android && ./gradlew assembleDebug"
	echo "It will be in platforms/android/app/build/outputs/apk/debug/app-debug.apk"
	echo "(./tools/install_android.sh --no-apt --build also copies it to $apk_name.apk)"
fi

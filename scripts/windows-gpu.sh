#!/usr/bin/env bash
# Linux x86-64 üzerinde Windows x64 Release testlerini çapraz derle.
set -euo pipefail
cd "$(dirname "$0")/.."
root="$PWD"
work="$root/build-windows-gpu"
mkdir -p "$work"
cd "$work"

fetch_checked() {
  local name=$1 url=$2 hash=$3
  if [[ ! -f $name ]]; then
    curl -fsSL --retry 3 "$url" -o "$name.part"
    echo "$hash  $name.part" | sha256sum -c -
    mv "$name.part" "$name"
  else
    echo "$hash  $name" | sha256sum -c -
  fi
}

llvm=llvm-mingw-20261215-ucrt-ubuntu-22.04-x86_64
fetch_checked llvm.tar.xz \
  "https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/$llvm.tar.xz" \
  7f4e94c4c3a22644d55d161c15c3c0cb4aae2373a83af87e460bb8c0af7058be
fetch_checked sdl.zip \
  https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-devel-3.4.22-VC.zip \
  8e2abf2c6a0d91593b1cc9af6da5368f916da7fc8defae1bb1921247ba30954b
fetch_checked headers.tar.gz \
  https://codeload.github.com/KhronosGroup/Vulkan-Headers/tar.gz/refs/tags/vulkan-sdk-1.4.370.0 \
  e5c30210ffe513138552c12f5e3cc98224c9982df6ed93a4b7c76e7a8524ac1e
fetch_checked vulkan-1.def \
  https://raw.githubusercontent.com/KhronosGroup/Vulkan-Loader/vulkan-sdk-1.4.370.0/loader/vulkan-1.def \
  9ba339b7f5ee2df28487698a6840ecf095fac58b415c2c89ad9f161e9d316378
fetch_checked cmake.zip \
  https://github.com/Kitware/CMake/releases/download/v4.2.3/cmake-4.2.3-windows-x86_64.zip \
  eb4ebf5155dbb05436d675706b2a08189430df58904257ae5e91bcba4c86933c

tar xf llvm.tar.xz
tar xf headers.tar.gz
unzip -oq sdl.zip
export PATH="$work/$llvm/bin:$PATH"
# Yalnızca içe aktarma kütüphanesi. Vulkan yükleyicisi hedef sisteme aittir.
x86_64-w64-mingw32-dlltool -d vulkan-1.def -l libvulkan-1.dll.a
headers="$work/Vulkan-Headers-vulkan-sdk-1.4.370.0"
cmake --fresh -S "$root" -B cross -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_SYSTEM_PROCESSOR=AMD64 \
  -DCMAKE_C_COMPILER=x86_64-w64-mingw32-clang \
  -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-clang++ \
  -DCMAKE_RC_COMPILER=x86_64-w64-mingw32-windres \
  "-DCMAKE_C_FLAGS=-ffile-prefix-map=$root=." "-DCMAKE_CXX_FLAGS=-ffile-prefix-map=$root=." \
  -DCMAKE_EXE_LINKER_FLAGS=-static -DSDL3_DIR="$work/SDL3-3.4.22/cmake" \
  -DVulkan_INCLUDE_DIR="$headers/include" -DVulkan_LIBRARY="$work/libvulkan-1.dll.a" \
  -DVulkan_GLSLC_EXECUTABLE="$(command -v glslc)" \
  -DMATHOT_GRAPHICS=ON -DMATHOT_GPU_TESTS=ON -DMATHOT_FILES=ON -DMATHOT_AUDIO=ON
cmake --build cross -j1
python3 "$root/scripts/gpu-paketi.py" "$llvm" "$headers"
sha256sum mathot-windows-gpu.zip > SHA256SUMS
cat SHA256SUMS

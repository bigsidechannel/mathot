#!/usr/bin/env bash
# Windows test paketlerini geçici, MBR bölümlü bir USB görüntüsüne kopyala.
set -euo pipefail

if [[ $# != 3 && $# != 4 ]]; then
  echo "Kullanım: $0 <açılmış-studio> <açılmış-gpu> <Vulkan-dizini> [çıktı.img]" >&2
  exit 2
fi
studio=$1
gpu=$2
runtime=$3
out_img=${4:-${MATHOT_VM_DISK:-}}
commit=$(tr -d '\r\n' < "$studio/COMMIT")
if [[ ! $commit =~ ^[0-9a-f]{40}$ || $commit != "$(tr -d '\r\n' < "$gpu/COMMIT")" ]]; then
  echo 'Windows test paketlerinin commit kayıtları geçersiz veya farklı.' >&2
  exit 1
fi

files=("$studio"/{COMMIT,studyo-windows.cmd,mathot-editor.exe,mathot-player.exe,SDL3.dll,editor-data,fixtures}
       "$gpu/mathot_device_test.exe" "$runtime/lvp_icd.x86_64.json" "$runtime"/*.dll)
for path in "${files[@]}" "$runtime/vulkan-1.dll" "$runtime/vulkan_lvp.dll"; do
  if [[ ! -e $path ]]; then
    echo "Eksik test girdisi: $path" >&2
    exit 1
  fi
done

# Fiziksel disk yolu kabul etme. Çıktı yalnızca normal görüntü dosyasıdır.
if [[ -n $out_img ]]; then
  if [[ $out_img == /dev/* ]]; then
    echo "Fiziksel aygıt yolu kabul edilmez: $out_img" >&2
    exit 2
  fi
  mkdir -p -- "$(dirname -- "$out_img")"
  rm -f -- "$out_img"
  image=$out_img
else
  image=$(mktemp --suffix=.img /tmp/mathot-windows-XXXXXXXX)
fi
trap 'rm -f -- "$image"' ERR
truncate -s 321M "$image"
echo '2048,655360,c' | sfdisk "$image" >/dev/null
mkfs.fat -F 32 -h 2048 --offset 2048 -n MATHOT86 "$image" >/dev/null
mcopy -i "$image@@1048576" -s "${files[@]}" ::
printf 'Commit %s\n' "$commit" >&2
printf '%s\n' "$image"

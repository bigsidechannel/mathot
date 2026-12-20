#!/usr/bin/env bash
# Windows test paketlerini geçici, MBR bölümlü bir USB görüntüsüne kopyala.
set -euo pipefail

if [[ $# != 3 ]]; then
  echo "Kullanım: $0 <açılmış-studio> <açılmış-gpu> <Vulkan-dizini>" >&2
  exit 2
fi
studio=$1
gpu=$2
runtime=$3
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

# Fiziksel disk yolu kabul etme. Çıktı yalnızca yeni oluşturulan dosyadır.
image=$(mktemp --suffix=.img /tmp/mathot-windows-XXXXXXXX)
trap 'rm -f -- "$image"' ERR
truncate -s 321M "$image"
echo '2048,655360,c' | sfdisk "$image" >/dev/null
mkfs.fat -F 32 -h 2048 --offset 2048 -n MATHOT86 "$image" >/dev/null
mcopy -i "$image@@1048576" -s "${files[@]}" ::
printf 'Commit %s\n' "$commit" >&2
printf '%s\n' "$image"

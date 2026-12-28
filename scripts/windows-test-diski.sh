#!/usr/bin/env bash
# Windows test paketlerini geçici, MBR bölümlü bir USB görüntüsüne kopyala.
set -euo pipefail

if [[ $# != 3 && $# != 4 ]]; then
  echo "Hata: Kullanım: $0 <açılmış-studio> <açılmış-gpu> <Vulkan-dizini> [çıktı.img]" >&2
  exit 2
fi

for idx in 1 2 3; do
  val="${!idx}"
  if [[ -z "${val//[[:space:]]/}" || "$val" == -* ]]; then
    echo "Hata: Geçersiz girdi yolu (argüman $idx)." >&2
    exit 2
  fi
done

studio=$1
gpu=$2
runtime=$3

if [[ $# == 4 ]]; then
  if [[ -z "${4//[[:space:]]/}" || "$4" == -* ]]; then
    echo "Hata: Geçersiz çıktı görüntüsü yolu." >&2
    exit 2
  fi
  out_img=$4
elif [[ -n "${MATHOT_VM_DISK+x}" && -n "${MATHOT_VM_DISK}" ]]; then
  if [[ -z "${MATHOT_VM_DISK//[[:space:]]/}" || "$MATHOT_VM_DISK" == -* ]]; then
    echo "Hata: Geçersiz MATHOT_VM_DISK yolu." >&2
    exit 2
  fi
  out_img=$MATHOT_VM_DISK
elif [[ -n "${MATHOT_VM_DISK+x}" && "${MATHOT_VM_DISK}" != "" ]]; then
  echo "Hata: Geçersiz MATHOT_VM_DISK yolu." >&2
  exit 2
else
  out_img=""
fi

for cmd in sfdisk mkfs.fat mcopy truncate od realpath; do
  if ! command -v "$cmd" >/dev/null 2>&1; then
    echo "Hata: Gerekli araç bulunamadı: $cmd" >&2
    exit 1
  fi
done

is_blocked_sys_path() {
  local p=$1
  [[ "$p" == "/" || "$p" == "/dev" || "$p" == /dev/* || "$p" == "/proc" || "$p" == /proc/* || "$p" == "/sys" || "$p" == /sys/* || "$p" == /run/udev/* ]]
}

check_real_dir() {
  local d=$1 label=$2 d_clean
  d_clean="${d%/}"
  [[ -n "$d_clean" ]] || d_clean="/"
  if [[ -L "$d_clean" || ! -d "$d" ]]; then
    echo "Hata: $label bulunamadı, klasör değil veya sembolik bağlantı: $d" >&2
    exit 1
  fi
}

check_real_file() {
  local f=$1 label=$2
  if [[ -L "$f" || ! -f "$f" || ! -s "$f" ]]; then
    echo "Hata: $label eksik, boş, normal dosya değil veya sembolik bağlantı: $f" >&2
    exit 1
  fi
}

check_dir_no_symlinks_nonempty() {
  local d=$1 label=$2 sym first
  check_real_dir "$d" "$label"
  sym="$(find "$d" -type l -print -quit)"
  if [[ -n "$sym" ]]; then
    echo "Hata: $label içinde sembolik bağlantı kabul edilmez: $sym" >&2
    exit 1
  fi
  first="$(find "$d" -type f -print -quit)"
  if [[ -z "$first" ]]; then
    echo "Hata: $label boş: $d" >&2
    exit 1
  fi
}

check_pe() {
  local p=$1 label=$2 sz mz pe_off pe_sig
  check_real_file "$p" "$label"
  sz=$(wc -c < "$p")
  if (( sz < 68 )); then
    echo "Hata: $label geçerli bir PE ikilisi değil (çok küçük): $p" >&2
    exit 1
  fi
  mz=$(od -An -tx1 -N2 "$p" | tr -d ' \n')
  if [[ "$mz" != "4d5a" ]]; then
    echo "Hata: $label geçerli bir PE ikilisi değil (MZ imzası yok): $p" >&2
    exit 1
  fi
  pe_off=$(od -An -tu4 -j60 -N4 "$p" | tr -d ' \n')
  if [[ ! "$pe_off" =~ ^[0-9]+$ ]] || (( pe_off < 64 || pe_off > sz - 6 )); then
    echo "Hata: $label geçerli bir PE ikilisi değil (bozuk PE ofseti): $p" >&2
    exit 1
  fi
  pe_sig=$(od -An -tx1 -j"$pe_off" -N4 "$p" | tr -d ' \n')
  if [[ "$pe_sig" != "50450000" ]]; then
    echo "Hata: $label geçerli bir PE ikilisi değil (PE imzası yok): $p" >&2
    exit 1
  fi
}

# Fiziksel disk, sanal dosya sistemi ve sembolik bağlantı çıktı yollarını reddet.
if [[ -n "$out_img" ]]; then
  if is_blocked_sys_path "$out_img"; then
    echo "Hata: Fiziksel aygıt veya sistem yolu kabul edilmez: $out_img" >&2
    exit 2
  fi
  out_notslash="${out_img%/}"
  [[ -n "$out_notslash" ]] || out_notslash="/"
  if [[ -L "$out_notslash" || -d "$out_notslash" || -b "$out_notslash" || -c "$out_notslash" || -p "$out_notslash" || -S "$out_notslash" ]]; then
    echo "Hata: Çıktı yolu normal dosya değil veya sembolik bağlantı: $out_img" >&2
    exit 2
  fi
  resolved_out="$(realpath -m -- "$out_img")"
  if is_blocked_sys_path "$resolved_out"; then
    echo "Hata: Fiziksel aygıt veya sistem yolu kabul edilmez: $out_img" >&2
    exit 2
  fi
  if [[ ( -e "$resolved_out" || -L "$resolved_out" ) && ( ! -f "$resolved_out" || -L "$resolved_out" ) ]]; then
    echo "Hata: Çözümlenen çıktı yolu normal dosya değil: $out_img" >&2
    exit 2
  fi
  out_parent="$(dirname -- "$out_img")"
  if [[ ( -e "$out_parent" || -L "$out_parent" ) && ! -d "$out_parent" ]]; then
    echo "Hata: Çıktı üst yolu klasör değil: $out_parent" >&2
    exit 1
  fi
fi

check_real_dir "$studio" "Açılmış studio dizini"
check_real_dir "$gpu" "Açılmış GPU dizini"
check_real_dir "$runtime" "Vulkan runtime dizini"

if [[ -n "$out_img" ]]; then
  for dir_check in "$studio" "$gpu" "$runtime"; do
    d_real="$(realpath -- "$dir_check")"
    if [[ "$resolved_out" == "$d_real" || "$resolved_out" == "$d_real"/* ]]; then
      echo "Hata: Çıktı görüntüsü girdi dizini içinde olamaz: $out_img" >&2
      exit 2
    fi
  done
fi

check_real_file "$studio/COMMIT" "studio COMMIT"
check_real_file "$gpu/COMMIT" "gpu COMMIT"
commit=$(tr -d '\r\n' < "$studio/COMMIT")
gpu_commit=$(tr -d '\r\n' < "$gpu/COMMIT")
if [[ ! "$commit" =~ ^[0-9a-f]{40}$ || "$commit" != "$gpu_commit" ]]; then
  echo "Hata: Windows test paketlerinin commit kayıtları geçersiz veya farklı." >&2
  exit 1
fi

check_real_file "$studio/studyo-windows.cmd" "studyo-windows.cmd"
check_real_file "$runtime/lvp_icd.x86_64.json" "lvp_icd.x86_64.json"
check_dir_no_symlinks_nonempty "$studio/editor-data" "editor-data"
check_dir_no_symlinks_nonempty "$studio/fixtures" "fixtures"

check_pe "$studio/mathot-editor.exe" "mathot-editor.exe"
check_pe "$studio/mathot-player.exe" "mathot-player.exe"
check_pe "$studio/SDL3.dll" "SDL3.dll"
check_pe "$gpu/mathot_device_test.exe" "mathot_device_test.exe"
check_pe "$runtime/vulkan-1.dll" "vulkan-1.dll"
check_pe "$runtime/vulkan_lvp.dll" "vulkan_lvp.dll"

shopt -s nullglob
runtime_dlls=("$runtime"/*.dll)
shopt -u nullglob
if (( ${#runtime_dlls[@]} < 2 )); then
  echo "Hata: Vulkan runtime dizininde yeterli DLL yok." >&2
  exit 1
fi
for dll in "${runtime_dlls[@]}"; do
  check_pe "$dll" "$(basename -- "$dll")"
done

files=(
  "$studio/COMMIT"
  "$studio/studyo-windows.cmd"
  "$studio/mathot-editor.exe"
  "$studio/mathot-player.exe"
  "$studio/SDL3.dll"
  "$studio/editor-data"
  "$studio/fixtures"
  "$gpu/mathot_device_test.exe"
  "$runtime/lvp_icd.x86_64.json"
  "${runtime_dlls[@]}"
)

tmp_img=""
cleanup() {
  if [[ -n "$tmp_img" ]]; then
    rm -f -- "$tmp_img"
  fi
}
trap cleanup EXIT

if [[ -n "$out_img" ]]; then
  mkdir -p -- "$(dirname -- "$out_img")"
  out_dir="$(cd "$(dirname -- "$out_img")" && pwd -P)"
  out_base="$(basename -- "$out_img")"
  if is_blocked_sys_path "$out_dir/$out_base"; then
    echo "Hata: Fiziksel aygıt veya sistem yolu kabul edilmez: $out_img" >&2
    exit 2
  fi
  if [[ -L "$out_dir/$out_base" || -d "$out_dir/$out_base" || -b "$out_dir/$out_base" || -c "$out_dir/$out_base" || -p "$out_dir/$out_base" || -S "$out_dir/$out_base" ]]; then
    echo "Hata: Çıktı yolu normal dosya değil veya sembolik bağlantı: $out_img" >&2
    exit 2
  fi
  tmp_img="$(mktemp "$out_dir/.${out_base}.tmp.XXXXXX")"
else
  tmp_img="$(mktemp --suffix=.img /tmp/mathot-windows-XXXXXXXX)"
fi

if ! truncate -s 321M "$tmp_img"; then
  echo "Hata: Disk görüntüsü boyutu ayarlanamadı." >&2
  exit 1
fi
if ! echo '2048,655360,c' | sfdisk "$tmp_img" >/dev/null; then
  echo "Hata: Disk bölüm tablosu oluşturulamadı." >&2
  exit 1
fi
if ! mkfs.fat -F 32 -h 2048 --offset 2048 -n MATHOT86 "$tmp_img" >/dev/null; then
  echo "Hata: FAT32 dosya sistemi oluşturulamadı." >&2
  exit 1
fi
if ! mcopy -i "$tmp_img@@1048576" -s "${files[@]}" ::; then
  echo "Hata: Dosyalar test diskine kopyalanamadı." >&2
  exit 1
fi

if [[ -n "$out_img" ]]; then
  mv -f -- "$tmp_img" "$out_img"
  image=$out_img
else
  image=$tmp_img
fi
tmp_img=""
printf 'Commit %s\n' "$commit" >&2
printf '%s\n' "$image"

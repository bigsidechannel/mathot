"""#67 ve #152: Temiz kurulum editör arşivinden bağımlılık, lisans, kodsuz örnek,
iki ölçek ve birleşik 2D oyun teslimi (PNG+Atlas animasyon, WAV, kural, paketleme,
taşınan başlatıcı eşliği ve hata korumaları) testi."""
import argparse
import json
import math
from pathlib import Path
import os
import shutil
import struct
import subprocess
import sys
import tarfile
import tempfile
import wave
import zipfile
import zlib

PNG_MAGIC = b"\x89PNG\r\n\x1a\n"


def _png_chunk(ctype: bytes, data: bytes) -> bytes:
    crc = zlib.crc32(ctype + data) & 0xFFFFFFFF
    return struct.pack(">I", len(data)) + ctype + data + struct.pack(">I", crc)


def _write_rgba_png(path: Path, width: int, height: int, row_bytes: bytes) -> None:
    raw = bytearray()
    for _ in range(height):
        raw.append(0)
        raw.extend(row_bytes)
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    data = (
        PNG_MAGIC
        + _png_chunk(b"IHDR", ihdr)
        + _png_chunk(b"IDAT", zlib.compress(bytes(raw), 9))
        + _png_chunk(b"IEND", b"")
    )
    path.write_bytes(data)


def write_solid_rgba_png(path: Path, width: int, height: int, rgba: bytes) -> None:
    _write_rgba_png(path, width, height, rgba * width)


def write_split_rgba_png(
    path: Path, width: int, height: int, left_rgba: bytes, right_rgba: bytes
) -> None:
    half = width // 2
    _write_rgba_png(path, width, height, left_rgba * half + right_rgba * (width - half))


def write_pcm_wav(path: Path) -> None:
    """Bağımlılıksız stdlib ile 16-bit mono PCM WAV yazar."""
    rate = 22050
    frames = int(rate * 0.12)
    samples = bytearray()
    for i in range(frames):
        val = int(16000 * math.sin(2.0 * math.pi * 440.0 * i / rate))
        samples.extend(struct.pack("<h", val))
    with wave.open(str(path), "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(rate)
        wf.writeframes(bytes(samples))


def _paeth(a: int, b: int, c: int) -> int:
    p = a + b - c
    pa = abs(p - a)
    pb = abs(p - b)
    pc = abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    if pb <= pc:
        return b
    return c


def read_png_rgba(path: Path) -> tuple[int, int, bytes]:
    """8-bit RGB veya RGBA PNG dosyasını RGBA8 baytlarına çözer."""
    data = path.read_bytes()
    if len(data) < 33 or not data.startswith(PNG_MAGIC):
        raise RuntimeError(f"Geçersiz PNG: {path}")
    pos = 8
    width = height = bit_depth = color_type = interlace = 0
    idat = bytearray()
    while pos + 8 <= len(data):
        length = struct.unpack(">I", data[pos : pos + 4])[0]
        ctype = data[pos + 4 : pos + 8]
        chunk = data[pos + 8 : pos + 8 + length]
        pos += 12 + length
        if ctype == b"IHDR":
            width, height, bit_depth, color_type, _c, _f, interlace = struct.unpack(
                ">IIBBBBB", chunk
            )
        elif ctype == b"IDAT":
            idat.extend(chunk)
        elif ctype == b"IEND":
            break
    if bit_depth != 8 or interlace != 0 or color_type not in (2, 6):
        raise RuntimeError(f"Desteklenmeyen PNG biçimi: {path}")
    bpp = 3 if color_type == 2 else 4
    stride = width * bpp
    raw = zlib.decompress(bytes(idat))
    out = bytearray(width * height * 4)
    prev = bytearray(stride)
    cur = bytearray(stride)
    off = 0
    for y in range(height):
        flt = raw[off]
        off += 1
        line = raw[off : off + stride]
        off += stride
        if flt == 0:
            cur[:] = line
        elif flt == 1:
            for i in range(stride):
                left = cur[i - bpp] if i >= bpp else 0
                cur[i] = (line[i] + left) & 0xFF
        elif flt == 2:
            for i in range(stride):
                cur[i] = (line[i] + prev[i]) & 0xFF
        elif flt == 3:
            for i in range(stride):
                left = cur[i - bpp] if i >= bpp else 0
                cur[i] = (line[i] + ((left + prev[i]) >> 1)) & 0xFF
        elif flt == 4:
            for i in range(stride):
                left = cur[i - bpp] if i >= bpp else 0
                up = prev[i]
                ul = prev[i - bpp] if i >= bpp else 0
                cur[i] = (line[i] + _paeth(left, up, ul)) & 0xFF
        else:
            raise RuntimeError(f"Bilinmeyen PNG filtresi ({flt}): {path}")
        if bpp == 4:
            out[y * width * 4 : (y + 1) * width * 4] = cur
        else:
            dst = y * width * 4
            for x in range(width):
                out[dst + x * 4 : dst + x * 4 + 3] = cur[x * 3 : x * 3 + 3]
                out[dst + x * 4 + 3] = 255
        prev, cur = cur, prev
    return width, height, bytes(out)


def sample_world_rgba(
    width: int, height: int, rgba: bytes, wx: float, wy: float
) -> tuple[int, int, int, int]:
    zoom = min(width / 16.0, height / 9.0)
    px = int(round(width * 0.5 + wx * zoom))
    py = int(round(height * 0.5 - wy * zoom))
    if px < 0 or py < 0 or px >= width or py >= height:
        raise RuntimeError(f"Dünya noktası ({wx},{wy}) ekran dışında ({px},{py})")
    off = (py * width + px) * 4
    return rgba[off], rgba[off + 1], rgba[off + 2], rgba[off + 3]


def _check_color(c: tuple[int, int, int, int], expect: str, label: str) -> None:
    r, g, b, a = c
    checks = {
        "red": a > 200 and r > 180 and g < 80 and b < 80,
        "green": a > 200 and g > 180 and r < 80 and b < 80,
        "blue": a > 200 and b > 180 and r < 80 and g < 80,
        "yellow": a > 200 and r > 180 and g > 180 and b < 80,
        "cyan": a > 200 and r < 100 and g > 160 and b > 180,
    }
    if not checks[expect]:
        raise RuntimeError(f"Piksel rengi hatalı ({label}): expect={expect} got={c}")


def _run_checked(cmd: list[str], cwd: Path, env: dict[str, str], label: str) -> str:
    res = subprocess.run(
        cmd, cwd=str(cwd), env=env, capture_output=True, text=True, timeout=45
    )
    if res.returncode != 0:
        raise RuntimeError(
            f"{label} başarısız (rc={res.returncode}):\n"
            f"CMD: {' '.join(cmd)}\n{res.stdout}\n{res.stderr}"
        )
    return res.stdout


def _parse_frame_x(frame_line: str) -> float:
    for part in frame_line.split():
        if part.startswith("x="):
            return float(part.split("=", 1)[1])
    raise RuntimeError(f"project_frame satırında x= yok: {frame_line}")


def run_integrated_delivery(
    editor: Path, root: Path, clean: Path, env: dict[str, str], shots_dir: Path | None
) -> None:
    """#152: Tek boş projeden 2 boyut UI, PNG+Atlas animasyon, WAV/kural, ayrı
    süreç yeniden açma + File/Tools Package Game, taşınan Unicode paket başlatıcı
    eşliği, görünür piksel kanıtı ve eksik kaynak/kayıt hatası korumaları."""
    ext = root / "dis_varliklar"
    ext.mkdir(parents=True, exist_ok=True)
    prop_png = ext / "prop.png"
    png_a = ext / "png_a.png"
    png_b = ext / "png_b.png"
    atlas_sheet = ext / "atlas_sheet.png"
    atlas_json = ext / "atlas_hero.atlas.json"
    hit_wav = ext / "hit.wav"

    write_solid_rgba_png(prop_png, 16, 16, b"\x00\xdc\xdc\xff")
    write_solid_rgba_png(png_a, 16, 16, b"\xff\x00\x00\xff")
    write_solid_rgba_png(png_b, 16, 16, b"\x00\xff\x00\xff")
    write_split_rgba_png(
        atlas_sheet, 32, 16, b"\x00\x00\xff\xff", b"\xff\xff\x00\xff"
    )
    atlas_json.write_text(
        json.dumps(
            {
                "format": "mathot-atlas-v1",
                "image": "atlas_sheet.png",
                "cell_w": 16,
                "cell_h": 16,
                "margin": 0,
                "spacing": 0,
                "frames": [
                    {
                        "id": "pose_a",
                        "x": 0,
                        "y": 0,
                        "w": 16,
                        "h": 16,
                        "pivot": [0.5, 0.5],
                    },
                    {
                        "id": "pose_b",
                        "x": 16,
                        "y": 0,
                        "w": 16,
                        "h": 16,
                        "pivot": [0.5, 0.5],
                    },
                ],
            }
        ),
        encoding="utf-8",
    )
    write_pcm_wav(hit_wav)

    shot_normal = (
        shots_dir / "delivery-editor-1360x824.png"
        if shots_dir
        else root / "delivery-editor-1360x824.png"
    )
    shot_compact = (
        shots_dir / "delivery-editor-960x660.png"
        if shots_dir
        else root / "delivery-editor-960x660.png"
    )

    # 1. Gerçek editör UI ile iki pencere boyutunda (1360x824 ve 960x660) kurulum.
    proj_normal = root / "entegre_proje_normal"
    proj_compact = root / "entegre_proje_compact"
    for label, flag, proj, exp_compact, exp_w, exp_h, shot in [
        ("normal", "--test-delivery-build", proj_normal, 0, 1360, 824, shot_normal),
        (
            "compact",
            "--test-delivery-build-compact",
            proj_compact,
            1,
            960,
            660,
            shot_compact,
        ),
    ]:
        out = _run_checked(
            [
                str(editor),
                flag,
                str(proj),
                str(prop_png),
                str(png_a),
                str(png_b),
                str(atlas_json),
                str(hit_wav),
                str(shot),
            ],
            clean,
            env,
            f"delivery_build({label})",
        )
        expected = (
            f"DELIVERY_BUILD_OK compact={exp_compact} size={exp_w}x{exp_h} "
            "scenes=2 nodes=3 clips=2 rules=3 tab=rules rules_hits_ok=1 clipped=0"
        )
        if expected not in out.splitlines():
            raise RuntimeError(f"Beklenen build satırı eksik ({label}):\n{out}")
        sw, sh, _ = read_png_rgba(shot)
        if sw < exp_w or sh < exp_h:
            raise RuntimeError(f"Editör ekran görüntüsü küçük ({label}): {sw}x{sh}")
        anim_txt = (proj / "scenes/main.mtscene.anim").read_text(encoding="utf-8")
        rules_txt = (proj / "scenes/main.mtscene.rules").read_text(encoding="utf-8")
        if (
            not anim_txt.startswith("mathot-anim-v2\n")
            or "|png|assets/png_a.png" not in anim_txt
            or "|atlas|assets/atlas_hero.atlas.json|pose_a" not in anim_txt
            or not rules_txt.startswith("mathot-rules-v1\n")
            or not (proj / "scenes/scene2.mtscene").is_file()
        ):
            raise RuntimeError(f"Kaydedilen proje dosyaları eksik ({label})")
        print(f"{expected} shot={sw}x{sh}")

    # 2. Ayrı süreçte yeniden açma + gerçek File/Tools Package Game dışa aktarma.
    pkg_out = root / "entegre_paket"
    pkg_compact_out = root / "entegre_paket_compact"
    for label, proj, out_dir in [
        ("normal", proj_normal, pkg_out),
        ("compact", proj_compact, pkg_compact_out),
    ]:
        re_out = _run_checked(
            [
                str(editor),
                "--test-delivery-reopen",
                str(proj / "project.mtproj"),
                str(out_dir),
            ],
            clean,
            env,
            f"delivery_reopen_export({label})",
        )
        exp_re = (
            "DELIVERY_REOPEN_EXPORT_OK scenes=2 nodes=3 clips=2 rules=3 "
            "file_export=1 tools_guard=1"
        )
        if exp_re not in re_out.splitlines():
            raise RuntimeError(f"Beklenen reopen/export satırı eksik ({label}):\n{re_out}")
        print(f"{exp_re} variant={label}")

    required_pkg_files = (
        "mathot-player",
        "oyna.sh",
        "VERSION.txt",
        "LICENSES/third_party.md",
        "project/project.mtproj",
        "project/scenes/main.mtscene",
        "project/scenes/main.mtscene.anim",
        "project/scenes/main.mtscene.rules",
        "project/scenes/scene2.mtscene",
        "project/assets/prop.png",
        "project/assets/png_a.png",
        "project/assets/png_b.png",
        "project/assets/atlas_sheet.png",
        "project/assets/atlas_hero.atlas.json",
        "project/assets/hit.wav",
    )
    for rel in required_pkg_files:
        p = pkg_out / rel
        if not p.is_file():
            raise RuntimeError(f"Dışa aktarılan pakette dosya eksik: {rel}")
    if not (pkg_out / "editor-data").is_dir():
        raise RuntimeError("Dışa aktarılan pakette editor-data klasörü eksik")
    for exe in ("mathot-player", "oyna.sh"):
        if not os.access(pkg_out / exe, os.X_OK):
            raise RuntimeError(f"Dışa aktarılan pakette çalıştırma izni yok: {exe}")

    # 3. Editör sabit adım eşliği (aynı koşuda 24 kare: PNG+Atlas + kural + ses + piksel).
    ed_anim_trace = root / "delivery-editor.anim.trace"
    ed_parity_out = _run_checked(
        [
            str(editor),
            "--test-delivery-parity",
            str(proj_normal / "project.mtproj"),
            str(ed_anim_trace),
        ],
        clean,
        env,
        "delivery_parity_editor",
    )
    exp_ed = (
        "DELIVERY_PARITY_EDITOR_OK frames=24 clips=2 audio_fires=1 "
        "audio_stream=1 score=10 colors_ok=1"
    )
    ed_lines = ed_parity_out.splitlines()
    if exp_ed not in ed_lines:
        raise RuntimeError(f"Editör eşlik kanıtı eksik:\n{ed_parity_out}")
    ed_rule_frames = [ln for ln in ed_lines if ln.startswith("project_frame=")]
    ed_anim_lines = ed_anim_trace.read_text(encoding="utf-8").splitlines()
    if len(ed_rule_frames) != 24 or len(ed_anim_lines) != 48:
        raise RuntimeError(
            f"Editör iz satır sayısı hatalı: rule={len(ed_rule_frames)} anim={len(ed_anim_lines)}"
        )
    print(exp_ed)

    # 4. Hata korumaları: eksik kaynak tanıları + başarısız kayıt atomik koruması.
    err_root = root / "hata_korumalari"
    err_root.mkdir(parents=True, exist_ok=True)

    missing_cases = [
        ("missing_png_frame", "assets/png_b.png", lambda d: (d / "assets/png_b.png").unlink()),
        (
            "missing_atlas_file",
            "assets/atlas_hero.atlas.json",
            lambda d: (d / "assets/atlas_hero.atlas.json").unlink(),
        ),
        (
            "missing_atlas_frame_id",
            "pose_b",
            lambda d: (d / "assets/atlas_hero.atlas.json").write_text(
                json.dumps(
                    {
                        **json.loads(
                            (d / "assets/atlas_hero.atlas.json").read_text(encoding="utf-8")
                        ),
                        "frames": [
                            f
                            for f in json.loads(
                                (d / "assets/atlas_hero.atlas.json").read_text(
                                    encoding="utf-8"
                                )
                            )["frames"]
                            if f["id"] != "pose_b"
                        ],
                    }
                ),
                encoding="utf-8",
            ),
        ),
        ("missing_wav_rule", "assets/hit.wav", lambda d: (d / "assets/hit.wav").unlink()),
        ("missing_sprite", "assets/prop.png", lambda d: (d / "assets/prop.png").unlink()),
    ]
    for case_name, needle, mutator in missing_cases:
        cdir = err_root / case_name
        shutil.copytree(proj_normal, cdir)
        mutator(cdir)
        mout = _run_checked(
            [str(editor), "--test-delivery-missing", str(cdir / "project.mtproj"), needle],
            clean,
            env,
            f"delivery_missing({case_name})",
        )
        if not any(
            ln.startswith(f"DELIVERY_MISSING_OK needle={needle} ")
            for ln in mout.splitlines()
        ):
            raise RuntimeError(f"Eksik kaynak tanısı eksik ({case_name}):\n{mout}")

    sf_dir = err_root / "save_fail"
    shutil.copytree(proj_normal, sf_dir)
    sf_out = _run_checked(
        [str(editor), "--test-delivery-save-fail", str(sf_dir / "project.mtproj")],
        clean,
        env,
        "delivery_save_fail",
    )
    exp_sf = (
        "DELIVERY_SAVE_FAIL_OK anim_preserved=1 rules_preserved=1 "
        "scene_preserved=1 dirty_kept=1"
    )
    if exp_sf not in sf_out.splitlines():
        raise RuntimeError(f"Başarısız kayıt atomik koruması eksik:\n{sf_out}")
    # Başarısız kayıt sonrasında proje diskten bozulmadan tekrar açılıp eşlik vermeli.
    sf_trace = err_root / "save_fail_verify.trace"
    sf_verify = _run_checked(
        [str(editor), "--test-delivery-parity", str(sf_dir / "project.mtproj"), str(sf_trace)],
        clean,
        env,
        "delivery_save_fail_reverify",
    )
    if exp_ed not in sf_verify.splitlines():
        raise RuntimeError(f"Save-fail sonrası yeniden açma başarısız:\n{sf_verify}")
    print(f"{exp_sf} missing_guards={len(missing_cases)}")

    # 5. Paketi boşluk + Unicode içeren temiz dizine taşı; tüm kaynak projeleri ve dış
    # varlıkları sil; paketi kendi başlatıcısıyla (oyna.sh) başka çalışma dizininden oynat.
    moved_pkg = root / "Temiz Sistem" / "Taşınmış Oyun Şölen 152"
    moved_pkg.parent.mkdir(parents=True, exist_ok=True)
    shutil.move(str(pkg_out), str(moved_pkg))
    for obsolete in (proj_normal, proj_compact, pkg_compact_out, ext, err_root):
        shutil.rmtree(obsolete)

    pl_anim_trace = root / "delivery-player.anim.trace"
    pl_shot0 = root / "delivery-player-f0.png"
    pl_shot1 = (
        shots_dir / "delivery-player-f12.png"
        if shots_dir
        else root / "delivery-player-f12.png"
    )
    pl_shot2 = (
        shots_dir / "delivery-player-f23.png"
        if shots_dir
        else root / "delivery-player-f23.png"
    )
    pl_out = _run_checked(
        [
            str(moved_pkg / "oyna.sh"),
            "--smoke-frames",
            "24",
            "--test-right",
            "--anim-trace",
            str(pl_anim_trace),
            str(pl_shot0),
            str(pl_shot1),
            str(pl_shot2),
        ],
        root,
        env,
        "delivery_moved_launcher",
    )
    pl_lines = pl_out.splitlines()
    for req in (
        "PLAYER_PROJECT_OK nodes=3 rules=3 frames=24 score=10",
        "PLAYER_AUDIO_STREAM active=1 fires=1",
    ):
        if req not in pl_lines:
            raise RuntimeError(f"Taşınan paket çıktısında beklenen satır yok ({req}):\n{pl_out}")
    if not any(
        ln.startswith("nocode_player ") and "audio=1 score=10 restarts=0" in ln
        for ln in pl_lines
    ):
        raise RuntimeError(f"Taşınan paket kural/ses özeti hatalı:\n{pl_out}")

    pl_rule_frames = [ln for ln in pl_lines if ln.startswith("project_frame=")]
    pl_anim_lines = pl_anim_trace.read_text(encoding="utf-8").splitlines()
    if pl_rule_frames != ed_rule_frames:
        raise RuntimeError(
            "Editör ve taşınan paket kural/konum izleri eşleşmiyor!\n"
            f"EDITOR:\n{ed_rule_frames}\nPLAYER:\n{pl_rule_frames}"
        )
    if pl_anim_lines != ed_anim_lines:
        raise RuntimeError(
            "Editör ve taşınan paket animasyon izleri eşleşmiyor!\n"
            f"EDITOR:\n{ed_anim_lines}\nPLAYER:\n{pl_anim_lines}"
        )

    # Animasyon iz anlamı: aynı koşuda PNG (node=1) ve Atlas (node=2) 0 -> 1 -> 0 döngüsü.
    anim_by_key: dict[tuple[int, int], dict[str, str]] = {}
    for ln in pl_anim_lines:
        kv = dict(tok.split("=", 1) for tok in ln.split())
        anim_by_key[(int(kv["frame"]), int(kv["node"]))] = kv
    for fidx, cur, png_rel, atlas_ref in [
        (0, "0", "assets/png_a.png", "assets/atlas_hero.atlas.json#pose_a"),
        (12, "1", "assets/png_b.png", "assets/atlas_hero.atlas.json#pose_b"),
        (23, "0", "assets/png_a.png", "assets/atlas_hero.atlas.json#pose_a"),
    ]:
        h_row = anim_by_key[(fidx, 1)]
        b_row = anim_by_key[(fidx, 2)]
        if h_row["current"] != cur or h_row["finished"] != "0" or h_row["asset"] != png_rel:
            raise RuntimeError(f"PNG animasyon karesi hatalı (f={fidx}): {h_row}")
        if b_row["current"] != cur or b_row["finished"] != "0" or b_row["atlas"] != atlas_ref:
            raise RuntimeError(f"Atlas animasyon karesi hatalı (f={fidx}): {b_row}")

    # Görünür piksel kanıtı: taşınan paketin f=0, f=12, f=23 karelerinde Hero/Beacon/Prop.
    for fidx, shot_path, h_col, b_col in [
        (0, pl_shot0, "red", "blue"),
        (12, pl_shot1, "green", "yellow"),
        (23, pl_shot2, "red", "blue"),
    ]:
        pw, ph, rgba = read_png_rgba(shot_path)
        hero_x = _parse_frame_x(pl_rule_frames[fidx])
        _check_color(sample_world_rgba(pw, ph, rgba, hero_x, 0.0), h_col, f"player-f{fidx}-hero")
        _check_color(sample_world_rgba(pw, ph, rgba, 0.5, 0.0), b_col, f"player-f{fidx}-beacon")
        _check_color(sample_world_rgba(pw, ph, rgba, 0.0, 2.5), "cyan", f"player-f{fidx}-prop")

    print(
        "DELIVERY_INTEGRATED_OK sizes=2 reopened=2 moved_unicode=1 "
        "parity_frames=24 anim_lines=48 audio_stream=1 audio_fires=1 "
        "score=10 pixels_ok=1 missing_guards=5 save_fail_guard=1"
    )


p = argparse.ArgumentParser()
p.add_argument("build_dir")
p.add_argument("--win-cross-dir", default="")
p.add_argument("--win-sdl-dll", default="")
p.add_argument("--shots-dir", default="")
args = p.parse_args()

repo = Path(__file__).resolve().parents[1]
build_dir = Path(args.build_dir).resolve()
version = (repo / "VERSION").read_text(encoding="utf-8").strip()
fixtures = repo / "tests/fixtures"
shots_dir = Path(args.shots_dir).resolve() if args.shots_dir else None
if shots_dir is not None:
    if shots_dir.exists():
        for png in shots_dir.glob("*.png"):
            png.unlink()
    shots_dir.mkdir(parents=True, exist_ok=True)

run_env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}

with tempfile.TemporaryDirectory() as root_str:
    root = Path(root_str)
    dist = root / "dist"
    clean = root / "temiz-kurulum"
    clean.mkdir()

    # Eksik derleme, kullanılabilir bir dağıtım gibi paketlenmemeli.
    incomplete = root / "eksik"
    incomplete.mkdir()
    for name in ("mathot-editor", "mathot-cube3d", "mathot-arcade", "editor-data"):
        (incomplete / name).symlink_to(build_dir / name)
    for case in ("eksik", "çalıştırılamaz"):
        if case == "çalıştırılamaz":
            (incomplete / "mathot-player").touch(mode=0o644)
        failed = subprocess.run(
            ["bash", repo / "scripts/paketle-uygulamalar.sh", incomplete, dist],
            capture_output=True, text=True, timeout=60,
        )
        if not failed.returncode or "mathot-player" not in failed.stderr or any(dist.glob("*.tar.gz")):
            raise RuntimeError(f"Oynatıcı {case} iken paketleme denetimi başarısız")

    # 1. Linux hazır editör uygulamasını SDK ve GPU testlerinden ayrı paketle
    subprocess.run(
        ["bash", repo / "scripts/paketle-uygulamalar.sh", build_dir, dist],
        check=True,
        timeout=60,
    )
    archive = dist / f"mathot-{version}-Apps-Linux-x86_64.tar.gz"
    if not archive.exists():
        raise RuntimeError("Linux editör arşivi üretilmedi")

    with tarfile.open(archive, "r:gz") as tf:
        tf.extractall(clean)
    app_dir = clean / f"mathot-{version}-Apps-Linux-x86_64"

    # Lisans, sürüm ve bağımlılık kontrolü (SDK/GPU testleri arşivde olmamalı)
    for rel in ("editor.sh", "mathot-editor", "editor-data", "VERSION.txt", "LICENSES/third_party.md"):
        if not (app_dir / rel).exists():
            raise RuntimeError(f"Temiz kurulum öğesi eksik: {rel}")
    for forbidden in ("include", "libmathot.a", "CTestTestfile.cmake"):
        if (app_dir / forbidden).exists():
            raise RuntimeError(f"SDK/test dosyası editör arşivine sızmış: {forbidden}")

    for name in ("mathot-editor", "mathot-player"):
        binary = app_dir / name
        if not binary.is_file() or not os.access(binary, os.X_OK):
            raise RuntimeError(f"Çalıştırılabilir dosya eksik: {binary}")
        ldd = subprocess.run(["ldd", binary], capture_output=True, text=True, check=True,
                             env={**os.environ, "LC_ALL": "C"})
        if "not found" in ldd.stdout:
            raise RuntimeError(f"{name} için eksik dinamik bağımlılık:\n{ldd.stdout}")

    # Grafik penceresi açmadan başlatıcının ikiliye aktardığı yolları denetle.
    probe = root / "Başlatıcı"
    probe.mkdir()
    shutil.copy2(app_dir / "editor.sh", probe)
    binary = probe / "mathot-editor"
    binary.write_text("""#!/bin/sh
pwd
printf '%s\\n' "$@"
""", encoding="utf-8")
    binary.chmod(0o755)
    relative = Path("İlk Proje")
    scene = relative / "project.mtproj"
    for params, expected_args in [
        (["--new-project", relative, "Oyun Adı"], ["--new-project", clean / relative, "Oyun Adı"]),
        ([scene], [clean / scene]),
        (["--project", scene], ["--project", clean / scene]),
        ([clean / scene], [clean / scene]),
        (["--compact"], ["--compact"]),
    ]:
        output = subprocess.check_output([probe / "editor.sh", *params], cwd=clean, text=True)
        if output.splitlines() != [str(probe), *map(str, expected_args)]:
            raise RuntimeError(f"Başlatıcı yolu veya argümanları değişti: {output}")

    # 2. İki hızda Oynat, yeniden açma ve bağımsız oyun aynı kareleri vermeli.
    def check_run(command, *required, count=60):
        result = subprocess.run(
            command, cwd=clean, env=run_env,
            capture_output=True, text=True, timeout=30,
        )
        lines = result.stdout.splitlines()
        frames = [line for line in lines if line.startswith("project_frame=")]
        if (result.returncode or len(frames) != count
                or any(line not in lines for line in required)):
            raise RuntimeError(f"{command} başarısız\n{result.stdout}\n{result.stderr}")
        return frames

    editor = app_dir / "editor.sh"
    for speed, flags, score, expected in [
        (4, [], 10, "max_x=0.500 final_x=-1.700 audio=1 score=10 restarts=1"),
        (1, ["--slow"], 0, "max_x=-1.717 final_x=-2.300 audio=0 score=0 restarts=1"),
    ]:
        proj = root / f"Temiz Kurulum Ornek {speed}"
        built = check_run(
            [editor, "--test-nocode-build", proj, fixtures / "images/red.png",
             fixtures / "images/green.png", fixtures / "audio/tone.wav", *flags],
            f"nocode_build {expected}",
        )
        for index, line in enumerate(built, start=1):
            if not line.startswith(f"project_frame={index} "):
                raise RuntimeError(f"Kurulumda adım sırası hatalı {index}")
        for total, edit, play in [
            (60, "--test-nocode-play", "--test-right"),
            (40, "--test-nocode-paced", "--test-right-paced"),
        ]:
            reopened = check_run(
                [editor, edit, proj, *flags], f"nocode_play {expected}", count=total,
            )
            player = check_run(
                [app_dir / "mathot-player", "--project", proj, "--smoke-frames", str(total), play],
                f"nocode_player {expected}",
                f"PLAYER_PROJECT_OK nodes=2 rules=4 frames={total} score={score}",
                count=total,
            )
            for index, (a, b) in enumerate(zip(reopened, player)):
                # Değişken sürede dört kare başına altı sabit adım işlenir.
                tick = index + 1 if total == 60 else 6 * (index // 4) + (0, 3, 5, 6)[index % 4]
                if (a != b or not a.startswith(f"project_frame={tick} ")
                        or (tick and a != built[tick - 1])):
                    raise RuntimeError(
                        f"{speed} birim/sn, kare {index + 1}, adım {tick} farklı\n{a}\n{b}"
                    )
            print(f"nocode_player speed={speed} frames={total} {expected}")

    # 3. #152 birleşik bağımsız 2D oyun teslimi zinciri
    run_integrated_delivery(editor, root, clean, run_env, shots_dir)

    # 4. İki ekran ölçeği (1x ve 2x) kontrolü (temiz kurulum ikilisiyle)
    scale_env = dict(run_env)
    scale_env.pop("SDL_VIDEODRIVER", None)
    scale_env.pop("SDL_VIDEO_DRIVER", None)
    scale_run = subprocess.run(
        [sys.executable, repo / "scripts/studyo-olcek.py", app_dir / "mathot-editor"],
        cwd=app_dir,
        env=scale_env,
        capture_output=True,
        text=True,
        timeout=60,
    )
    scale_ok = scale_run.returncode == 0

    # 5. Windows hazır editör arşivi (SDK ve GPU testlerinden ayrı)
    win_msg = ""
    if args.win_cross_dir and args.win_sdl_dll:
        subprocess.run(
            [
                sys.executable,
                repo / "scripts/paketle-windows-editor.py",
                "--cross-dir",
                args.win_cross_dir,
                "--sdl-dll",
                args.win_sdl_dll,
                "--out",
                dist,
            ],
            check=True,
            timeout=60,
        )
        wzip = dist / f"mathot-{version}-Apps-Windows-x86_64.zip"
        with zipfile.ZipFile(wzip, "r") as zf:
            names = set(zf.namelist())
        pref = f"mathot-{version}-Apps-Windows-x86_64/"
        for rel in ("editor.bat", "mathot-editor.exe", "mathot-player.exe", "SDL3.dll", "VERSION.txt", "LICENSES/third_party.md"):
            if pref + rel not in names:
                raise RuntimeError(f"Windows editör arşivinde eksik: {rel}")
        win_msg = f" win_app={wzip.name}"

    if shots_dir is not None:
        shots = sorted(p.name for p in shots_dir.glob("*.png"))
        if len(shots) > 4:
            raise RuntimeError(f"En fazla 4 ekran görüntüsü bekleniyordu: {shots}")
        print(f"DELIVERY_SHOTS_OK count={len(shots)} shots={','.join(shots)}")

    print(
        f"delivery_ok linux_app={archive.name} nocode=matched integrated=ok "
        f"two_scales={'ok' if scale_ok else 'skipped'}{win_msg}"
    )
    if not scale_ok:
        raise RuntimeError(f"İki ekran ölçeği kontrolü başarısız:\n{scale_run.stdout}\n{scale_run.stderr}")

#!/usr/bin/env python3
import argparse
import hashlib
import json
import re
import shutil
import struct
import sys
import zlib
from datetime import date, datetime, timezone
from pathlib import Path

from PIL import Image, ImageOps, UnidentifiedImageError

SCHEMA_VERSION = 1
ICON_SIZE = (32, 32)
COVER_SIZE = (128, 96)
COVER_BACKGROUND = (232, 244, 252, 255)
NDS_MIN_BYTES = 512
NDS_WARN_BYTES = 50 * 1024 * 1024
NDS_MAX_BYTES = 100 * 1000 * 1000
SITE_WARN_BYTES = 1000 * 1000 * 1000
REQUIRED_KEYS = ("id", "name", "author", "version", "version_code", "file", "description")
OPTIONAL_KEYS = ("tags", "players", "added_date", "changelog", "screenshots")
MAX_LENGTHS = {"id": 48, "name": 48, "author": 48, "version": 16, "file": 64, "description": 300}
OPTIONAL_LENGTHS = {"tags": 95, "players": 8, "changelog": 160}
MAX_SHOTS = 3
MAX_TAG_LENGTH = 15
SHOT_BACKGROUND = (0, 0, 0, 255)
ID_PATTERN = re.compile(r"[a-z0-9]+(-[a-z0-9]+)*")
FILE_PATTERN = re.compile(r"[A-Za-z0-9_-][A-Za-z0-9._-]*\.nds")
FONT_CHARACTERS = {chr(code) for code in range(32, 127)} | set("áéíóúÁÉÍÓÚñÑüÜ¿¡")
IGNORED_FILES = {"Thumbs.db", "desktop.ini"}


class Report:
    def __init__(self):
        self.errors = 0

    def error(self, path, message):
        self.errors += 1
        print(f"::error file={path.as_posix()}::{message}")

    def warning(self, path, message):
        print(f"::warning file={path.as_posix()}::{message}")


def parse_info(path, report):
    try:
        text = path.read_text(encoding="utf-8-sig")
    except UnicodeDecodeError:
        report.error(path, "info.txt no está guardado en UTF-8")
        return None
    values = {}
    for number, line in enumerate(text.splitlines(), 1):
        if not line.strip():
            continue
        key, separator, value = line.partition("=")
        key = key.strip()
        if not separator:
            report.error(path, f"línea {number}: falta el signo = (formato clave=valor)")
        elif key in values:
            report.error(path, f"línea {number}: la clave '{key}' está repetida")
        elif key not in REQUIRED_KEYS + OPTIONAL_KEYS:
            report.warning(path, f"línea {number}: la clave '{key}' no se usa")
        else:
            values[key] = value.strip()
    return values


def validate_info(folder, info_path, info, report):
    before = report.errors
    for key in REQUIRED_KEYS:
        if not info.get(key):
            report.error(info_path, f"falta el campo obligatorio '{key}'")
    if report.errors > before:
        return False
    for key, limit in MAX_LENGTHS.items():
        if len(info[key]) > limit:
            report.error(info_path, f"'{key}' supera los {limit} caracteres")
    if not ID_PATTERN.fullmatch(info["id"]):
        report.error(info_path, "'id' solo admite minúsculas, números y guiones")
    elif info["id"] != folder.name:
        report.error(info_path, f"'id' ({info['id']}) debe ser igual al nombre de la carpeta ({folder.name})")
    if not re.fullmatch(r"[1-9][0-9]{0,8}", info["version_code"]):
        report.error(info_path, "'version_code' debe ser un entero positivo (1, 2, 3...)")
    if not FILE_PATTERN.fullmatch(info["file"]):
        report.error(info_path, "'file' debe terminar en .nds y usar solo letras sin tildes, números, punto, guion o guion bajo")
    validate_optional(info_path, info, report)
    for key in ("description", "changelog", "tags", "players"):
        invalid = sorted({character for character in info.get(key, "") if not 32 <= ord(character) <= 255})
        if invalid:
            report.error(info_path, f"'{key}' tiene caracteres fuera de Latin-1: {' '.join(invalid)}")
    for key in ("name", "author", "version"):
        unsupported = sorted(set(info[key]) - FONT_CHARACTERS)
        if unsupported:
            report.warning(info_path, f"'{key}' tiene caracteres que la tienda no podrá dibujar: {' '.join(unsupported)}")
    return report.errors == before


def split_list(value):
    return [item.strip() for item in value.split(",") if item.strip()]


def validate_optional(info_path, info, report):
    for key, limit in OPTIONAL_LENGTHS.items():
        if len(info.get(key, "")) > limit:
            report.error(info_path, f"'{key}' supera los {limit} caracteres")
    if any(len(tag) > MAX_TAG_LENGTH for tag in split_list(info.get("tags", ""))):
        report.error(info_path, f"cada tag admite hasta {MAX_TAG_LENGTH} caracteres")
    added = info.get("added_date")
    if added:
        try:
            if not re.fullmatch(r"\d{4}-\d{2}-\d{2}", added):
                raise ValueError
            date.fromisoformat(added)
        except ValueError:
            report.error(info_path, "'added_date' debe ser una fecha real en formato YYYY-MM-DD")
    shots = split_list(info.get("screenshots", ""))
    if len(shots) > MAX_SHOTS or len(set(shots)) != len(shots):
        report.error(info_path, f"'screenshots' admite hasta {MAX_SHOTS} archivos distintos")


def image_size(path):
    try:
        with Image.open(path) as source:
            return source.size
    except (UnidentifiedImageError, OSError, Image.DecompressionBombError):
        return None


def load_shots(folder, names, files, report):
    shots = []
    for name in names:
        path = folder / name
        if name not in files or not path.is_file():
            report.error(folder, f"no existe la captura '{name}'")
        elif image_size(path) != COVER_SIZE:
            report.error(path, "la captura debe ser una imagen de 128x96 exactos")
        elif (pixels := convert_image(path, COVER_SIZE, SHOT_BACKGROUND, report)) is not None:
            shots.append(pixels)
    return shots


def find_image(folder, stem, files, report):
    matches = [name for name in (f"{stem}.png", f"{stem}.jpg") if name in files]
    if len(matches) != 1:
        report.error(folder, f"debe haber exactamente un {stem}.png o {stem}.jpg")
        return None
    return folder / matches[0]


def to_native_pixels(image):
    words = []
    for red, green, blue, alpha in zip(*[iter(image.tobytes())] * 4):
        if alpha < 128:
            words.append(0)
        else:
            words.append(0x8000 | (blue >> 3) << 10 | (green >> 3) << 5 | red >> 3)
    return struct.pack(f"<{len(words)}H", *words)


def convert_image(path, size, background, report):
    try:
        with Image.open(path) as source:
            image = ImageOps.exif_transpose(source).convert("RGBA")
    except (UnidentifiedImageError, OSError, Image.DecompressionBombError):
        report.error(path, "la imagen está dañada o no es un PNG/JPG válido")
        return None
    image = ImageOps.contain(image, size, Image.Resampling.LANCZOS)
    canvas = Image.new("RGBA", size, background)
    offset = ((size[0] - image.width) // 2, (size[1] - image.height) // 2)
    canvas.alpha_composite(image, offset)
    return to_native_pixels(canvas)


def short_hash(data):
    return hashlib.sha1(data).hexdigest()[:8]


def check_nds(path, report):
    size = path.stat().st_size
    with path.open("rb") as stream:
        head = stream.read(64)
    if head.startswith(b"version https://git-lfs"):
        report.error(path, "es un puntero de Git LFS, no el juego real (no uses LFS)")
    elif size < NDS_MIN_BYTES:
        report.error(path, "es demasiado pequeño para ser un .nds válido")
    elif size > NDS_MAX_BYTES:
        report.error(path, f"pesa {size} bytes y supera el límite de GitHub (100 MB)")
    else:
        if size > NDS_WARN_BYTES:
            report.warning(path, "pesa más de 50 MB: GitHub avisará y la descarga en la DSi será muy lenta")
        return size
    return None


def file_crc32(path):
    checksum = 0
    with path.open("rb") as stream:
        while chunk := stream.read(1 << 20):
            checksum = zlib.crc32(chunk, checksum)
    return f"{checksum:08x}"


def load_game(folder, report):
    before = report.errors
    files = {entry.name for entry in folder.iterdir() if not entry.name.startswith(".") and entry.name not in IGNORED_FILES}
    if "info.txt" not in files:
        report.error(folder, "falta info.txt")
        return None
    info_path = folder / "info.txt"
    info = parse_info(info_path, report)
    if info is None or not validate_info(folder, info_path, info, report):
        return None
    icon_path = find_image(folder, "icon", files, report)
    cover_path = find_image(folder, "cover", files, report)
    nds_path = folder / info["file"]
    if info["file"] not in files or not nds_path.is_file():
        report.error(info_path, f"no existe el archivo '{info['file']}' (mayúsculas y minúsculas cuentan)")
        return None
    shot_names = split_list(info.get("screenshots", ""))
    expected = {"info.txt", info["file"], *shot_names} | {path.name for path in (icon_path, cover_path) if path}
    for extra in sorted(files - expected):
        report.error(folder / extra, "archivo sobrante: no está declarado en info.txt")
    for path, wanted in ((icon_path, ICON_SIZE), (cover_path, COVER_SIZE)):
        if path and (found := image_size(path)) and found != wanted:
            report.warning(path, f"mide {found[0]}x{found[1]} y se redimensionará a {wanted[0]}x{wanted[1]}")
    shots = load_shots(folder, shot_names, files, report)
    size = check_nds(nds_path, report)
    if not icon_path or not cover_path or size is None:
        return None
    icon = convert_image(icon_path, ICON_SIZE, (0, 0, 0, 0), report)
    cover = convert_image(cover_path, COVER_SIZE, COVER_BACKGROUND, report)
    if report.errors > before:
        return None
    game_id = info["id"]
    entry = {
        "id": game_id,
        "name": info["name"],
        "author": info["author"],
        "version": info["version"],
        "version_code": int(info["version_code"]),
        "file": info["file"],
        "size_bytes": size,
        "crc32": file_crc32(nds_path),
        "sha256": hashlib.sha256(nds_path.read_bytes()).hexdigest(),
        "description": info["description"],
        "icon_path": f"assets/{game_id}/icon.bin",
        "cover_path": f"assets/{game_id}/cover.bin",
        "nds_path": f"games/{game_id}/{info['file']}",
        "icon_hash": short_hash(icon),
        "cover_hash": short_hash(cover),
    }
    for key in ("players", "added_date", "changelog"):
        if info.get(key):
            entry[key] = info[key]
    if info.get("tags"):
        entry["tags"] = ",".join(split_list(info["tags"]))
    if shots:
        entry["screenshots"] = [{"path": f"assets/{game_id}/shot{number}.bin", "hash": short_hash(pixels)} for number, pixels in enumerate(shots, 1)]
    return entry, nds_path, icon, cover, shots


def load_store(path, report):
    try:
        data = json.loads(path.read_text(encoding="utf-8-sig"))
        return str(data["latest_version"]), int(data["latest_version_code"])
    except (OSError, ValueError, KeyError, TypeError):
        report.error(path, 'debe ser JSON como {"latest_version":"1.0","latest_version_code":1}')
        return None


def build(root, output):
    report = Report()
    store = load_store(root / "store.json", report)
    games_folder = root / "games"
    folders = sorted(path for path in games_folder.glob("*") if path.is_dir()) if games_folder.is_dir() else []
    games = [game for folder in folders if (game := load_game(folder, report))]
    owners = {}
    for entry, nds_path, *_ in games:
        key = entry["file"].lower()
        if key in owners:
            report.error(nds_path, f"'{entry['file']}' ya lo usa el juego '{owners[key]}': en la SD se pisarían")
        owners[key] = entry["id"]
    if report.errors:
        print(f"Catálogo NO generado: {report.errors} error(es).")
        return 1
    if sum(entry["size_bytes"] for entry, *_ in games) > SITE_WARN_BYTES:
        report.warning(games_folder, "el sitio supera 1 GB, el límite de GitHub Pages")
    shutil.rmtree(output, ignore_errors=True)
    output.mkdir(parents=True)
    for entry, nds_path, icon, cover, shots in games:
        images = [(entry["icon_path"], icon), (entry["cover_path"], cover)]
        images += [(shot["path"], data) for shot, data in zip(entry.get("screenshots", []), shots)]
        for relative, data in images:
            target = output / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
        target = output / entry["nds_path"]
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(nds_path, target)
    catalog = {
        "schema_version": SCHEMA_VERSION,
        "store_latest_version": store[0],
        "store_latest_version_code": store[1],
        "generated_at": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "games": [entry for entry, *_ in games],
    }
    text = json.dumps(catalog, ensure_ascii=False, separators=(",", ":"))
    (output / "catalog.json").write_text(text, encoding="utf-8")
    print(f"Catálogo generado con {len(games)} juego(s) en {output.as_posix()}/")
    return 0


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", type=Path, default=Path("."))
    parser.add_argument("--output", type=Path, default=Path("public"))
    arguments = parser.parse_args()
    return build(arguments.root, arguments.output)


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
import argparse
import hashlib
import socket
import struct
import sys
from pathlib import Path

CHUNK = 16384
FORBIDDEN = set('/\\:*?"<>|')
REPLIES = {
    1: "cabecera no válida",
    2: "nombre de archivo rechazado",
    3: "tamaño no permitido",
    4: "no hay espacio libre en la SD",
    5: "error al escribir en la SD",
    6: "el SHA-256 no coincide",
}


def check_name(name):
    if not (5 <= len(name) < 64 and name.lower().endswith((".nds", ".sav"))):
        return "debe terminar en .nds o .sav y tener entre 5 y 63 caracteres"
    if name.startswith(".") or ".." in name or FORBIDDEN & set(name):
        return "no puede empezar por punto ni contener .. o símbolos reservados"
    if any(not 32 <= ord(character) <= 126 for character in name):
        return "renómbralo sin tildes, ñ ni símbolos especiales"
    return None


def expect_ok(connection):
    answer = connection.recv(1)
    if not answer:
        raise ConnectionError("la DSi cerró la conexión")
    if answer[0]:
        raise ConnectionError(REPLIES.get(answer[0], f"error {answer[0]}"))


def send(address, port, path):
    size = path.stat().st_size
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        while chunk := stream.read(1 << 20):
            digest.update(chunk)
    name = path.name.encode("ascii")
    header = struct.pack("<4sBBHI32s", b"GNSH", 1, 1, len(name), size, digest.digest())
    with socket.create_connection((address, port), timeout=30) as connection:
        connection.sendall(header + name)
        expect_ok(connection)
        sent = 0
        with path.open("rb") as stream:
            while chunk := stream.read(CHUNK):
                connection.sendall(chunk)
                sent += len(chunk)
                print(f"\rEnviando {path.name}: {sent * 100 // size}%", end="", flush=True)
        print()
        expect_ok(connection)


def main():
    parser = argparse.ArgumentParser(description="Envía un .nds o .sav a GNShop por la red local")
    parser.add_argument("ip")
    parser.add_argument("file", type=Path)
    parser.add_argument("--port", type=int, default=5000)
    arguments = parser.parse_args()
    if not arguments.file.is_file():
        parser.error("no existe el archivo")
    problem = check_name(arguments.file.name)
    if problem:
        parser.error(problem)
    if not arguments.file.stat().st_size:
        parser.error("el archivo está vacío")
    try:
        send(arguments.ip, arguments.port, arguments.file)
    except OSError as error:
        print(f"\nNo se pudo enviar: {error}", file=sys.stderr)
        return 1
    print("Recibido y verificado por la DSi.")
    return 0


if __name__ == "__main__":
    sys.exit(main())

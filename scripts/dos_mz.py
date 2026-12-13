"""Validate a DOS MZ executable and its relocation bounds."""

import struct


def validate_exe(path):
    data = path.read_bytes()
    if len(data) < 28 or data[:2] != b"MZ":
        raise ValueError(f"{path}: missing DOS MZ header")
    last, pages, relocations, paragraphs = struct.unpack_from("<4H", data, 2)
    relocation_offset = struct.unpack_from("<H", data, 24)[0]
    header_size = paragraphs * 16
    image_size = (pages - 1) * 512 + (last or 512)
    if not (last < 512 and 28 <= header_size < image_size <= len(data)
            and 28 <= relocation_offset <= header_size
            and relocation_offset + 4 * relocations <= header_size):
        raise ValueError(f"{path}: invalid DOS MZ image bounds")

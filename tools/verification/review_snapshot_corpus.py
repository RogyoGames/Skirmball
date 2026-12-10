"""Compare independently decodable referee packets on a bounded corpus from a real match."""
import argparse
import json
from pathlib import Path
import statistics
import struct
from time import perf_counter_ns
import zlib


def packed_bytes(value: int) -> int:
    return max(1, (value.bit_length() + 6) // 7)


def frames(path: Path) -> list[tuple[int, int, bytes]]:
    data = path.read_bytes()
    if len(data) < 8 or len(data) > 2 * 1024 * 1024 or data[:4] != b"SKFR":
        raise ValueError("Invalid referee state corpus")
    if struct.unpack_from("<I", data, 4)[0] not in (21, 23, 24, 25):
        raise ValueError("Unknown referee state layout")
    samples: list[tuple[int, int, bytes]] = []
    offset = 8
    while offset < len(data):
        if len(data) - offset < 8:
            raise ValueError("Incomplete frame header")
        tick, bits = struct.unpack_from("<II", data, offset)
        offset += 8
        length = (bits + 7) // 8
        if not 0 < length <= 65536 or offset + length > len(data):
            raise ValueError(f"Incomplete or invalid state at tick {tick}")
        if samples and tick <= samples[-1][0]:
            raise ValueError("Non-monotonic match corpus")
        samples.append((tick, bits, data[offset:offset + length]))
        offset += length
    if not samples or len(samples) > 320:
        raise ValueError("Unexpected frame count")
    return samples


def size_summary(sizes: list[int]) -> dict[str, int | float]:
    ordered = sorted(sizes)
    return dict(median_bytes=statistics.median(ordered), p95_bytes=ordered[(len(ordered) * 95 + 99) // 100 - 1],
                maximum_bytes=ordered[-1], above_950_bytes=sum(size > 950 for size in sizes))


def review(path: Path) -> dict[str, object]:
    samples = frames(path)
    raw = [len(body) + packed_bytes(bits << 1) for _, bits, body in samples]
    methods = {}
    for level in (1, 3, 6):
        sizes, encode_us, decode_us = [], [], []
        accepted = 0
        for (_, bits, body), unchanged in zip(samples, raw, strict=True):
            start = perf_counter_ns()
            encoded = zlib.compress(body, level)
            encode_us.append((perf_counter_ns() - start) / 1000)
            if len(body) < 512 or len(encoded) + 32 > len(body):
                sizes.append(unchanged)
                continue
            start = perf_counter_ns()
            decoded = zlib.decompress(encoded)
            decode_us.append((perf_counter_ns() - start) / 1000)
            if decoded != body:
                raise ValueError("A frame failed to round-trip")
            sizes.append(packed_bytes((bits << 1) | 1) + packed_bytes(len(encoded)) + len(encoded))
            accepted += 1
        methods[f"zlib_{level}"] = dict(**size_summary(sizes), accepted_frames=accepted,
                                        median_encode_us=statistics.median(encode_us),
                                        median_decode_us=statistics.median(decode_us) if decode_us else None)
    return dict(frames=len(samples), first_tick=samples[0][0], last_tick=samples[-1][0],
                raw=size_summary(raw), candidates=methods, zlib_runtime=zlib.ZLIB_RUNTIME_VERSION)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("corpus", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.write_text(json.dumps(review(args.corpus), indent=2) + "\n", encoding="utf-8")

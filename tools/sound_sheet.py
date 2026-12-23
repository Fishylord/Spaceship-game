"""Draws sounds as pictures, since Claude cannot hear them: time to the right, pitch upwards (40 Hz to 16 kHz), loud is bright.
Usage: python tools/sound_sheet.py out.png file.wav ...    Needs nothing but Python."""
import cmath, math, struct, sys, wave, zlib

W, H, N = 230, 120, 1024
TWIDDLE = [cmath.exp(-2j * math.pi * k / N) for k in range(N // 2)]
REVERSED = [int(f"{i:010b}"[::-1], 2) for i in range(N)]
COLOURS = [bytes(int(255 * min(1, max(0, c))) for c in (v * 1.6, v * 1.8 - 0.7, 0.25 * v if v < 0.6 else (v - 0.5) * 1.6)) for v in (i / 255 for i in range(256))]


def fft(x):
    a = [x[i] for i in REVERSED]
    size = 2
    while size <= N:
        half, step = size // 2, N // size
        for start in range(0, N, size):
            for k in range(half):
                t = TWIDDLE[k * step] * a[start + k + half]
                u = a[start + k]
                a[start + k], a[start + k + half] = u + t, u - t
        size *= 2
    return a


def sheet(path, columns=W):
    with wave.open(path) as w:
        channels, count = w.getnchannels(), w.getnframes()
        raw = struct.unpack(f"<{count * channels}h", w.readframes(count))
    x = [sum(raw[i:i + channels]) / channels / 32768 for i in range(0, len(raw), channels)]
    rows = [[0.0] * columns for _ in range(H)]
    bins = [40 * 400 ** (r / (H - 1)) / 48000 * N for r in range(H)]
    for c in range(columns):
        at = int(c * max(0, count - N) / max(1, columns - 1))
        part = x[at:at + N] + [0.0] * max(0, N - len(x) + at)
        f = fft([v * (0.5 - 0.5 * math.cos(2 * math.pi * i / N)) for i, v in enumerate(part)])
        power = [abs(v) ** 2 for v in f[:N // 2]]
        for r, b in enumerate(bins):
            low, high = int(b), max(int(b) + 1, int(bins[min(r + 1, H - 1)]))
            db = 10 * math.log10(max(power[low:high]) * (b / 40 + 1) + 1e-9)
            rows[H - 1 - r][c] = min(1, max(0, (db + 30) / 70))
    return rows, count / 48000


def main():
    out, files = sys.argv[1], sys.argv[2:]
    wide = 6 if len(files) > 1 else 1
    columns = W if wide > 1 else 1400
    if len(files) > 8:
        from concurrent.futures import ProcessPoolExecutor
        with ProcessPoolExecutor(8) as pool: parts = list(pool.map(sheet, files))
    else: parts = [sheet(f, columns) for f in files]
    lines = []
    for i in range(0, len(parts), wide):
        for y in range(H):
            line = bytearray()
            for rows, _ in parts[i:i + wide]:
                for v in rows[y]: line += COLOURS[int(v * 255)]
                line += b"\x50\x80\xb0" * 3
            line += b"\0" * (3 * wide * (columns + 3) - len(line))
            lines.append(b"\0" + bytes(line))
        lines += [b"\0" + b"\x50\x80\xb0" * (wide * (columns + 3))] * 3
    chunk = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    with open(out, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", wide * (columns + 3), len(lines), 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(b"".join(lines))) + chunk(b"IEND", b""))
    for i, (path, (_, seconds)) in enumerate(zip(files, parts)): print(f"row {i // wide + 1}, column {i % wide + 1}: {path.replace(chr(92), '/').rsplit('/', 1)[-1]}  {seconds:.2f} s")


if __name__ == "__main__": main()

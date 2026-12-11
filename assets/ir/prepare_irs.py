"""Prepares the built-in cab IRs (Python 3, standard library only).

Each source IR is level-matched: scaled so that its energy (sum of squared
samples, at its own sample rate) is 0.125**2, the same scale CabBlock applies
to IR files a user loads. Everything else (length, sample rate, bit depth)
is kept. Written as 24-bit mono WAV.

    python assets/ir/prepare_irs.py <source.wav> <destination.wav>

Licences: see assets/ir/<maker>/LICENSE.txt and CREDITS.md.
"""
import math
import struct
import sys
import wave


def read_mono(path):
    with open(path, "rb") as f:
        data = f.read()
    fmt_at = data.find(b"fmt ")
    audio_format, channels, rate, _, _, bits = struct.unpack("<HHIIHH", data[fmt_at + 8:fmt_at + 24])
    data_at = data.find(b"data")
    size = struct.unpack("<I", data[data_at + 4:data_at + 8])[0]
    raw = data[data_at + 8:data_at + 8 + size]
    width = bits // 8
    frame = width * channels
    samples = []
    for i in range(0, len(raw) - frame + 1, frame):
        chunk = raw[i:i + width]  # first channel
        if audio_format == 3:
            samples.append(struct.unpack("<f" if width == 4 else "<d", chunk)[0])
        else:
            samples.append(int.from_bytes(chunk, "little", signed=True) / float(1 << (bits - 1)))
    return rate, samples


def main(source, destination):
    rate, samples = read_mono(source)
    energy = math.sqrt(sum(s * s for s in samples))
    gain = 0.125 / energy
    scaled = [s * gain for s in samples]
    peak = max(abs(s) for s in scaled)
    assert peak < 1.0, "would clip"

    with wave.open(destination, "wb") as out:
        out.setnchannels(1)
        out.setsampwidth(3)
        out.setframerate(rate)
        frames = bytearray()
        for s in scaled:
            frames += int(round(s * 8388607)).to_bytes(3, "little", signed=True)
        out.writeframes(bytes(frames))

    print(f"{destination}: {rate} Hz, {len(samples)} samples, gain {20 * math.log10(gain):+.1f} dB, peak {20 * math.log10(peak):.1f} dBFS")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])

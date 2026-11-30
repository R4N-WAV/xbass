"""Spectrogram contact sheet of the rendered sound pack (visual check; not a substitute for listening).
usage: python tools/spectrograms.py audio_tests/renders/48000 audio_tests/spectrograms_48k.png   (needs numpy, pillow)"""
import sys, glob, wave, os
import numpy as np
from PIL import Image, ImageDraw, ImageFont

FONT = os.path.join(os.path.dirname(__file__), "..", "design", "fonts", "IBMPlexMono-Bold.ttf")

def read(p):
    w = wave.open(p); n = w.getnframes(); b = np.frombuffer(w.readframes(n), dtype=np.uint8).reshape(-1, 3)
    v = b[:, 0].astype(np.int32) | (b[:, 1].astype(np.int32) << 8) | (b[:, 2].astype(np.int32) << 16)
    v = np.where(v >= 1 << 23, v - (1 << 24), v) / 8388607.0
    return v.reshape(-1, 2).mean(1), w.getframerate()

def main(src, dst):
    files = sorted(glob.glob(os.path.join(src, "0*.wav")))
    W, H = 700, 220
    rows = (len(files) + 1) // 2
    sheet = Image.new("RGB", (W * 2 + 30, (H + 34) * rows + 10), (230, 230, 228)); d = ImageDraw.Draw(sheet)
    f = ImageFont.truetype(FONT, 14); fs_ = ImageFont.truetype(FONT, 10)
    for i, p in enumerate(files):
        x, fs = read(p); N = 8192; hop = 256; win = np.hanning(N)
        S = 20 * np.log10(np.array([np.abs(np.fft.rfft(x[k:k + N] * win)) for k in range(0, len(x) - N, hop)]).T + 1e-9)
        S -= S.max()
        freqs = np.fft.rfftfreq(N, 1 / fs); ylog = np.logspace(np.log10(20), np.log10(16000), H)
        img = np.clip((S[np.searchsorted(freqs, ylog)][::-1] + 90) / 90, 0, 1)
        rgb = np.stack([img ** 0.8, img ** 1.4 * 0.85, img ** 2.6 * 0.5], -1)
        cx = 10 + (i % 2) * (W + 10); cy = 10 + (i // 2) * (H + 34)
        d.text((cx, cy), os.path.basename(p)[:-4].upper(), font=f, fill=(60, 60, 60))
        sheet.paste(Image.fromarray((rgb * 255).astype(np.uint8)).resize((W, H)), (cx, cy + 20))
        for hz in (50, 100, 1000, 10000):
            yy = cy + 20 + H - int(H * np.log10(hz / 20) / np.log10(16000 / 20))
            d.line([(cx, yy), (cx + 8, yy)], fill=(255, 255, 255)); d.text((cx + 10, yy - 7), str(hz), font=fs_, fill=(255, 255, 255))
    sheet.save(dst)

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])

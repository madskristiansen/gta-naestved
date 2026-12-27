"""MP3 -> 16-bit stereo WAV at an even loudness, for the radio. python -I radio_wav.py <dir>"""
import sys, glob, wave, numpy as np, miniaudio
for f in sorted(glob.glob(sys.argv[1] + "/*.mp3")):
    d = miniaudio.decode_file(f, miniaudio.SampleFormat.SIGNED16, 2, 32000); a = np.frombuffer(d.samples, np.int16).astype(float) / 32768; g = .13 / max(1e-4, np.sqrt((a ** 2).mean())); a = np.tanh(a * g * 1.05); w = wave.open(f[:-3] + "wav", "wb"); w.setnchannels(2); w.setsampwidth(2); w.setframerate(32000); w.writeframes((a * 32000).astype("<i2").tobytes()); w.close(); print(f[-7:], round(len(a) / 64000), "s gain", round(g, 2))

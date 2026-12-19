"""Compare ARM renders. Run the current host's 'probe' and 'demos' modes on both binaries.

    python tools/compare.py build/refine/v2 build/refine/final build/Mist-AB.wav

Needs NumPy. Each source directory should contain high, held-a, held-dawn, blue-hour
and ion-trail (16-bit, stereo, 44.1 kHz WAVs). Nothing is written to the inputs.
"""
from pathlib import Path
import sys
import wave

import numpy as np

rate = 44100


def read(folder, name):
    with wave.open(str(folder / (name + '.wav'))) as f:
        assert f.getparams()[:3] == (2, 2, rate)
        return np.frombuffer(f.readframes(f.getnframes()), '<i2').reshape(-1, 2) / 32768.


def db(power):
    return 10 * np.log10(power)


def analyze(folder):
    # A6, dry and without detune. Exclude DC and allow six bins for
    # pitch error and sidelobes around each harmonic in this one-second FFT.
    tone = read(folder, 'high')[-rate:, 0]
    energy = abs(np.fft.rfft(tone * np.hanning(rate))) ** 2
    freq = np.arange(len(energy))
    harmonics = (freq > 10) & (abs((freq + 880) % 1760 - 880) <= 6)
    other = (freq > 10) & ~harmonics
    ratio = db(energy[other].sum() / energy[harmonics].sum())
    print(folder, f'nonharmonic / harmonic power {ratio:.2f} dB')

    # In a moving stack, measuring seven stationary spectral peaks is
    # misleading. Compare a narrow centre band with the rest of the cluster.
    lead = read(folder, 'held-a')[10000:300000].mean(axis=1)
    f = np.fft.rfftfreq(len(lead), 1/rate)
    energy = abs(np.fft.rfft(lead * np.hanning(len(lead)))) ** 2
    distance = abs(f-440)
    core = energy[distance < .4].sum()
    others = energy[(distance > .4) & (distance < 15)].sum()
    print(f'A4 centre band / rest of fundamental cluster {db(core/others):.2f} dB')
    l, r = read(folder, 'held-dawn')[10000:300000].T
    print(f'Dawn stereo side / mid {db(np.mean((l-r)**2)/np.mean((l+r)**2)):.2f} dB')
    return ratio


def comparison(old, new, path):
    a, b = analyze(old), analyze(new)
    print(f'Nonharmonic ratio change {b-a:+.2f} dB')
    takes = []
    frames = 0
    for name, length in [('held-dawn', 7), ('held-a', 7), ('blue-hour', 3.5), ('ion-trail', 3.5)]:
        pair = [read(folder, name)[:int(rate * length)].copy() for folder in (old, new)]
        assert pair[0].shape == pair[1].shape
        # Same fade and target RMS within each pair. Never amplify or limit.
        for x in pair:
            x[-8820:] *= np.linspace(1, 0, 8820)[:, None]
        levels = [np.mean(x*x) ** .5 for x in pair]
        for label, x, level in zip(('A', 'B'), pair, levels):
            print(f'{frames/rate:6.2f}s {name:<10} {label}  RMS {db(level**2):.2f} dBFS, '
                  f'mono {db(np.mean(x.mean(axis=1)**2)):.2f} dBFS, L/R correlation {np.corrcoef(x.T)[0,1]:.3f}')
            gap = np.zeros((int((.22 if label == 'A' else .55) * rate), 2))
            takes.extend([x * (min(levels) / level), gap])
            frames += len(x) + len(gap)
    audio = np.vstack(takes)
    assert np.isfinite(audio).all() and abs(audio).max() < 1
    with wave.open(str(path), 'wb') as f:
        f.setparams((2, 2, rate, 0, 'NONE', 'not compressed'))
        f.writeframes(np.rint(audio*32768).astype('<i2').tobytes())


if __name__ == '__main__':
    comparison(*map(Path, sys.argv[1:]))

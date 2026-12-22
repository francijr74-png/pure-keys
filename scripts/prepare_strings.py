"""Build the Pure Strings folder from VSCO 2 CE master 440300901dfe9275fd84e0b7763af1f8443ae62e.
Usage: python3 scripts/prepare_strings.py /path/to/VSCO-2-CE "/output/Pure Strings"
Requires numpy and soundfile. VSCO uses C3 for MIDI 60.
"""
import re
import sys
from pathlib import Path
import numpy as np
import soundfile as sf

root, output = map(Path, sys.argv[1:])
output.mkdir(exist_ok=True, parents=True)
sections = ['Solo Contrabass', 'Cello Section', 'Viola Section', 'Violin Section']
for section, name in enumerate(sections):
    for path in sorted((root/'Strings'/name).glob('*/*.wav')):
        if path.parent.name.lower() != 'susvib' or path.name.endswith('_2.wav'):
            continue
        pitch, sharp, octave, dynamic = re.search(r'_([A-G])(#?)(\d)_v(\d)', path.name).groups()
        midi = (int(octave)+2)*12 + 'C D EF G A B'.index(pitch) + bool(sharp)
        x, rate = sf.read(path, always_2d=True)
        assert rate == 44100 and x.shape[1] == 2
        # Keep bow attacks, remove excessive leading silence and balance section levels.
        onset = np.flatnonzero(np.abs(x).max(axis=1) > .025*np.abs(x).max())[0]
        x = x[max(0,onset-int(.08*rate)):]
        rms = np.sqrt(np.mean(x[rate:4*rate]**2))
        x *= min(.92/np.abs(x).max(), (.085 if dynamic=='1' else .122)/rms)
        sf.write(output/f'S{section}_{midi}_{int(dynamic!="1")}.flac',x,rate,subtype='PCM_24')
assert len(list(output.glob('S*.flac')))==100

"""Decode the handset's AMR effects for the runtime's PCM mixer."""
import io
from pathlib import Path
import subprocess
import sys
import wave
import zipfile


def pcm_wave(amr):
    samples = subprocess.run(
        ["ffmpeg", "-v", "error", "-f", "amr", "-i", "pipe:0",
         "-ar", "8000", "-ac", "1", "-f", "s16le", "pipe:1"],
        input=amr, stdout=subprocess.PIPE, check=True,
    ).stdout
    output = io.BytesIO()
    with wave.open(output, "wb") as clip:
        clip.setparams((1, 2, 8000, 0, "NONE", "not compressed"))
        clip.writeframes(samples)
    return output.getvalue()


source, target = map(Path, sys.argv[1:])
temporary = target.with_suffix(".tmp")
with zipfile.ZipFile(source) as jar, zipfile.ZipFile(temporary, "w") as port:
    for entry in jar.infolist():
        data = jar.read(entry)
        if entry.filename.lower().endswith(".amr"):
            data = pcm_wave(data)
        port.writestr(entry, data)
temporary.replace(target)

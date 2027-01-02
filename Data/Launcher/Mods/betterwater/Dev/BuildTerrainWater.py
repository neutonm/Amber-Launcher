"""Generate the standalone, terrain-only MM7 true-color LWD. Requires NumPy."""
from pathlib import Path
import struct
import zlib

import numpy as np

SIZE = 256
FRAMES = 32
DEST = Path(__file__).resolve().parents[1] / "Assets" / "terrainwater.bitmaps.lwd"


def waves():
    """Seamless swells with a shorter cross sea. Integral harmonics loop in time."""
    rng = np.random.default_rng(1147)
    k = np.fft.fftfreq(SIZE) * SIZE
    x, y = np.meshgrid(k, k)
    bands = []
    for wavelength, angle, spread, strength in (
        (48, 0.19, 0.68, 0.48),
        (19, -0.36, 0.49, 0.66),
        (10, 0.53, 0.85, 0.45),
        (5, -0.08, 0.79, 0.22),
    ):
        along = x*np.sin(angle) + y*np.cos(angle)
        across = x*np.cos(angle) - y*np.sin(angle)
        frequency = SIZE / wavelength
        spectrum = np.exp(-0.5*(((along-frequency)/(0.48*frequency))**2
                                + (across/(spread*frequency))**2))
        noise = rng.normal(size=x.shape) + 1j*rng.normal(size=x.shape)
        coeff = noise * spectrum * (along > 0)
        coeff *= strength / np.std(np.fft.ifft2(coeff).real)
        speed = np.maximum(1, np.rint(np.sqrt(np.hypot(x, y))*0.53))
        bands.append((coeff, speed))

    for i in range(FRAMES):
        phase = -2j*np.pi*i / FRAMES
        surface = [np.fft.ifft2(c*np.exp(phase*s)).real for c, s in bands]
        swell, chop, wavelets, detail = surface
        slope = swell + chop + wavelets + detail
        # Dark faces, cool sky on the backs, occasional small silver crests.
        sky = (0.5 + 0.5*np.tanh(0.83*slope-0.28))**1.6
        glint = np.clip((slope-1.75)*0.94, 0, 1)**2
        depth = np.tanh(swell + 0.32*chop)
        rgb = np.array([19, 52, 84]) + sky[..., None]*[42, 50, 52]
        rgb += depth[..., None]*[3, 7, 6] + glint[..., None]*[85, 81, 72]
        yield np.rint(rgb[..., ::-1]).astype('uint8').tobytes()


def pack(frames):
    header = bytearray(0x120)
    struct.pack_into('<4s4s', header, 0, b'LOD', b'MMVI')
    struct.pack_into('<32s', header, 0x54, b'Terrain water')
    struct.pack_into('<III', header, 0xa4, 100, 0, 1)
    directory = bytearray(32*FRAMES)
    body = bytearray()
    for i, frame in enumerate(frames):
        name = f'twave{i:02}'.encode('ascii')
        data = zlib.compress(frame)
        bitmap = struct.pack('<16sII8HII', name, SIZE**2, len(data), SIZE, SIZE,
                             8, 8, SIZE-1, SIZE-1, 0, 0, len(frame), 0x12)
        record = bitmap + data + bytes(4)
        struct.pack_into('<16sII', directory, 32*i, name, len(directory)+len(body), len(record))
        body.extend(record)
    struct.pack_into('<16sIIIH', header, 0x100, b'bitmaps', len(header),
                     len(directory)+len(body), 0, FRAMES)
    return header + directory + body


if __name__ == '__main__':
    DEST.write_bytes(pack(waves()))

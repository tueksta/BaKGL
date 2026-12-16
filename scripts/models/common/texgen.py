# Shared helpers for generated textures (numpy, Pillow)
import numpy as np
from PIL import Image


def fbm(n, octaves=6, beta=2.0, seed=0):
    # Periodic noise: white noise filtered in frequency space (tiles seamlessly)
    r = np.random.default_rng(seed)
    f = np.fft.fftfreq(n)
    fx, fy = np.meshgrid(f, f)
    k = np.sqrt(fx**2 + fy**2); k[0, 0] = 1
    spec = (r.normal(size=(n, n)) + 1j*r.normal(size=(n, n))) / k**(beta/2)
    spec[0, 0] = 0
    img = np.real(np.fft.ifft2(spec))
    return (img - img.mean()) / img.std()

def save(path, rgb):
    Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8)).save(path, quality=90)

#!/usr/bin/python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Exercise the installed GTK window and compare the displayed pixels under Xvfb."""

from pathlib import Path
from subprocess import check_output, CalledProcessError, Popen
import tempfile
import time
import gi
gi.require_version("Gdk", "3.0")
gi.require_version("Gtk", "3.0")
from gi.repository import Gdk, Gtk
Gtk.init([])


def tool(*args):
    return check_output(["xdotool", *args], text=True, timeout=5).strip()


def expect(process, left, right):
    root = Gdk.get_default_root_window()
    for _ in range(100):
        if process.poll() is not None:
            raise RuntimeError("viewer exited before rendering")
        # In the 1024x768 test display the 720x480 window sits at the origin
        # or at the centre. Locate it so decorations do not affect sampling.
        try:
            windows = tool("search", "--onlyvisible", "--name", "^Image Viewer").splitlines()
        except CalledProcessError:
            windows = []
        if windows:
            window = windows[0]
            geom = dict(l.split("=") for l in tool("getwindowgeometry", "--shell", window).splitlines())
            x, y, width, height = (int(geom[k]) for k in ("X", "Y", "WIDTH", "HEIGHT"))
            pix = Gdk.pixbuf_get_from_window(root, x, y, width, height)
            if pix:
                buf = pix.get_pixels()
                def sample(column):
                    start = (height // 2) * pix.get_rowstride() + column * pix.get_n_channels()
                    return buf[start:start + 3]
                if sample(width // 4) == bytes([left] * 3) and sample(3 * width // 4) == bytes([right] * 3):
                    return window
        time.sleep(0.05)
    raise RuntimeError(f"expected grey levels {left} and {right}")


def run(*args):
    with Popen(["/Programs/image-viewer", *args]) as process:
        try:
            if args:
                expect(process, 0x10, 0x90)
                print("File opened independently of filename extension")
                return
            window = expect(process, 0x20, 0xe0)
            tool("windowfocus", "--sync", window)
            for key, left, right in [("p", 0xf0, 0x40), ("s", 0x60, 0xb0), ("j", 0x20, 0xe0)]:
                tool("key", "alt+" + key)
                expect(process, left, right)
            print("All three sample buttons displayed the provider pixels")
        finally:
            process.terminate()


run()
with tempfile.TemporaryDirectory() as folder:
    path = Path(folder) / "test without extension"
    path.write_bytes(b"sample-image-png\n\x10\x90")
    run(str(path))

# A real PNG with two constant halves, no filename extension and a space.
# Only the installed Image v1 module decodes the selected bytes.
import struct
import zlib


def png_chunk(kind, data):
    return (struct.pack('>I', len(data)) + kind + data +
            struct.pack('>I', zlib.crc32(kind + data)))


def requester(process, window):
    tool('windowfocus', '--sync', window)
    tool('key', '--clearmodifiers', 'ctrl+o')
    dialog = tool('search', '--sync', '--onlyvisible', '--name', '^Open image$').splitlines()[-1]
    tool('windowfocus', '--sync', dialog)
    time.sleep(.2)
    # Check that the actual shared library opened this dialog.
    assert '/System/Libraries/FileRequester.so' in Path(f'/proc/{process.pid}/maps').read_text()


with tempfile.TemporaryDirectory() as folder:
    path = Path(folder) / 'actual image'
    path.write_bytes(bytes.fromhex('89504e470d0a1a0a') +
                     png_chunk(b'IHDR', struct.pack('>IIBBBBB', 2, 1, 8, 0, 0, 0, 0)) +
                     png_chunk(b'IDAT', zlib.compress(bytes([0, 48, 192]))) +
                     png_chunk(b'IEND', b''))
    with Popen(['/Programs/image-viewer', str(path)]) as direct:
        try:
            expect(direct, 48, 192)
            assert '/System/Libraries/FileRequester.so' not in Path(f'/proc/{direct.pid}/maps').read_text()
            print('A real PNG opened directly without loading FileRequester')
            if not Path('/System/Libraries/FileRequester.so').is_file():
                w = expect(direct, 48, 192)
                tool('windowfocus', '--sync', w)
                tool('key', '--clearmodifiers', 'ctrl+o')
                dialog = tool('search', '--sync', '--onlyvisible', '--name', '^Open image unavailable$').splitlines()[-1]
                tool('windowfocus', '--sync', dialog)
                tool('key', 'Escape')
                expect(direct, 48, 192)
                print('Missing optional requester left the picture intact')
                raise SystemExit(0)
        finally:
            direct.terminate()
    with Popen(['/Programs/image-viewer']) as proc:
        try:
            w = expect(proc, 0x20, 0xe0)
            requester(proc, w)
            tool('key', 'Escape')
            w = expect(proc, 0x20, 0xe0)
            requester(proc, w)
            tool('type', '--clearmodifiers', '--delay', '10', str(path))
            tool('key', 'Return')
            expect(proc, 48, 192)
            print('Shared requester preserved the current image on cancel and opened a real PNG')
        finally:
            proc.terminate()

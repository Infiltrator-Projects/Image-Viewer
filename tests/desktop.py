#!/usr/bin/python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Drive the packaged application in a disposable X11 session and isolated profile."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import time
import gi
gi.require_version("Gdk","3.0")
gi.require_version("Gtk","3.0")
from gi.repository import Gdk, Gio, Gtk
Gtk.init([])

evidence=Path(os.environ["RUNNER_TEMP"])/"viewer-checks"
evidence.mkdir(exist_ok=True)
def tool(*args):
    return subprocess.check_output(["xdotool",*args],text=True,timeout=5).strip()

def key(*keys):
    tool("key","--clearmodifiers",*keys)
    time.sleep(.22)

def wait(predicate,what):
    for _ in range(75):
        if proc.poll() is not None:
            raise RuntimeError("Viewer stopped before "+what)
        try:
            result=predicate()
            if result:
                return result
        except subprocess.CalledProcessError:
            pass
        time.sleep(.08)
    raise AssertionError(what+" failed. Windows "+tool("search","--onlyvisible","--name",".","getwindowname","%@"))

def focus(pattern):
    win=wait(lambda:tool("search","--onlyvisible","--name",pattern).splitlines()[0],"find "+pattern)
    tool("windowfocus","--sync",win)
    return win

def shot(tag):
    root=Gdk.get_default_root_window()
    pix=Gdk.pixbuf_get_from_window(root,0,0,root.get_width(),root.get_height())
    pix.savev(str(evidence/(tag+".png")),"png",[],[])

with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    home=root/"home"
    home.mkdir()
    env=dict(os.environ,HOME=str(home),XDG_CONFIG_HOME=str(home/".config"),
             XDG_DATA_HOME=str(home/".local/share"),XDG_CACHE_HOME=str(home/".cache"),
             GSETTINGS_BACKEND="memory",LC_ALL="C.UTF-8")
    launcher=Gio.DesktopAppInfo.new_from_filename("/usr/share/applications/image-viewer.desktop")
    assert launcher and launcher.get_name()=="Image Viewer"
    photos=root/"photos"
    photos.mkdir()
    for ext in ("avif","bmp","gif","jpg","png","svg","tiff"):
        shutil.copyfile("build/fixtures/coast."+ext,photos/("coast."+ext))
    (photos/"coast.aaa").write_bytes(b"not a picture")
    for ext in ("avif","bmp","gif","jpg","png","svg","tiff"):
        with subprocess.Popen(["/Programs/image-viewer",str(photos/("coast."+ext))],env=env) as proc:
            try:
                w=focus("^Image Viewer .*coast[.]"+ext)
                time.sleep(.3)
                geo=dict(x.split("=") for x in tool("getwindowgeometry","--shell",w).splitlines())
                x,y,width,height=(int(geo[k]) for k in ("X","Y","WIDTH","HEIGHT"))
                pix=Gdk.pixbuf_get_from_window(Gdk.get_default_root_window(),x,y,width,height)
                raw=pix.get_pixels()
                stride,channels=pix.get_rowstride(),pix.get_n_channels()
                def pixel(u,v):
                    i=int(v)*stride+int(u)*channels
                    return tuple(raw[i:i+3])
                # Test flat-colour areas of the sun and sea in a fit-width view.
                sun=pixel(.72*width,height/2-.128*width+12)
                sea=pixel(.08*width,height/2+.16*width+12)
                assert sun[0]>200 and sun[1]>175 and sun[2]<195, (ext,sun)
                assert sea[0]<65 and 65<sea[1]<155 and 90<sea[2]<178, (ext,sea)
                print("Verified installed window pixels",ext,flush=True)
                if ext!="png": continue
                shot("picture")
                key("alt+h","a")
                focus("^About Image Viewer$")
                shot("about")
                key("Escape")
                tool("windowfocus","--sync",w)
                print("Verified Image Viewer in the launcher and About dialog",flush=True)
                key("Right")
                wait(lambda:"coast.svg" in tool("getwindowname",w),"next picture")
                key("Left")
                wait(lambda:"coast.png" in tool("getwindowname",w),"previous picture")
                key("Home")
                wait(lambda:"coast.avif" in tool("getwindowname",w),"first supported picture")
                key("End","Left","Left")
                wait(lambda:"coast.png" in tool("getwindowname",w),"last and previous")
                key("F9","ctrl+F9")
                time.sleep(1.2)
                shot("gallery")
                key("ctrl+F9","F9")
                key("ctrl+r")
                wait(lambda:"*" in tool("getwindowname",w),"rotation")
                key("ctrl+z")
                wait(lambda:"*" not in tool("getwindowname",w),"undo")
                key("ctrl+shift+z")
                wait(lambda:"*" in tool("getwindowname",w),"redo")
                key("ctrl+shift+s")
                focus("^Save As")
                copy=root/"turned.png"
                tool("type","--clearmodifiers","--delay","5",str(copy))
                key("Return")
                # This RGBA picture must prompt before writing a flattened frame.
                focus("^Save picture$")
                assert not copy.exists()
                key("alt+s")
                wait(copy.exists,"Save As")
                assert copy.read_bytes()[16:24]==bytes.fromhex("0000016800000280")
                assert (photos/"coast.png").read_bytes()==Path("build/fixtures/coast.png").read_bytes()
                tool("windowfocus","--sync",w)
                key("ctrl+c")
                paste=Gtk.Clipboard.get(Gdk.SELECTION_CLIPBOARD).wait_for_image()
                assert paste and (paste.get_width(),paste.get_height())==(360,640)
                key("alt+Return")
                focus("^Image Properties$")
                shot("properties")
                key("Escape")
                tool("windowfocus","--sync",w)
                key("F5","space","Escape")
                key("Delete")
                focus("^Move to Trash$")
                key("Escape")
                assert copy.exists()
                tool("windowfocus","--sync",w)
                key("ctrl+comma")
                focus("^Preferences$")
                shot("preferences")
                key("alt+d")
                focus("^Default image viewer$")
                shot("defaults")
                key("alt+s")
                defaults=home/".config/mimeapps.list"
                wait(lambda:defaults.exists() and "image/png=image-viewer.desktop" in defaults.read_text(),
                     "default application for installed PNG")
                for m in ("jpeg","png","bmp","avif","svg+xml","gif","tiff"):
                    assert "image/"+m+"=image-viewer.desktop" in defaults.read_text(), defaults.read_text()
                assert "image/webp=image-viewer.desktop" not in defaults.read_text()
                print("Navigation, rotation, undo, redo, gallery, Save As, copy, properties, trash cancellation and desktop defaults passed",flush=True)
            except Exception:
                shot("failure-"+ext)
                raise
            finally:
                proc.terminate()

    # Two single-pixel greyscale pages. No duration means no automatic advance.
    from struct import pack
    pages=bytearray(b"II"+pack("<HI",42,8))
    for n in range(2):
        at=len(pages)+2+9*12+4
        entries=((256,4,1),(257,4,1),(258,3,8),(259,3,1),(262,3,1),
                 (273,4,at),(277,3,1),(278,4,1),(279,4,1))
        pages+=pack("<H",len(entries))
        for tag,kind,value in entries:
            pages+=pack("<HHII",tag,kind,1,value)
        pages+=pack("<IBB",0 if n else at+2,255*n,0)
    (root/"pages.tif").write_bytes(pages)

    def centre():
        geo=dict(x.split("=") for x in tool("getwindowgeometry","--shell",w).splitlines())
        x=int(geo["X"])+int(geo["WIDTH"])//2
        y=int(geo["Y"])+int(geo["HEIGHT"])//2
        return Gdk.pixbuf_get_from_window(Gdk.get_default_root_window(),x,y,1,1).get_pixels()[0]

    with subprocess.Popen(["/Programs/image-viewer",str(root/"pages.tif")],env=env) as proc:
        try:
            w=focus("^Image Viewer .*pages[.]tif .*Page 1 of 2")
            time.sleep(.4)
            assert centre()<8
            key("ctrl+Page_Down")
            wait(lambda:"Page 2 of 2" in tool("getwindowname",w) and centre()>247,"second page")
            key("ctrl+Page_Up")
            wait(lambda:"Page 1 of 2" in tool("getwindowname",w) and centre()<8,"first page")
            print("Untimed page navigation passed",flush=True)
        finally:
            proc.terminate()

    # Timed black/white frames with separate LZW streams.
    animation=bytearray(b"GIF89a"+bytes.fromhex("01000100800000 000000 ffffff"))
    for pixel in (0,1):
        animation+=bytes.fromhex("21f9040019000000 2c000000000100010000 0202")
        animation+=bytes((0x44+8*pixel,1,0))
    animation.append(0x3b)
    (root/"timed.gif").write_bytes(animation)
    with subprocess.Popen(["/Programs/image-viewer",str(root/"timed.gif")],env=env) as proc:
        try:
            w=focus("^Image Viewer .*timed[.]gif")
            wait(lambda:centre()>247,"white animation frame")
            wait(lambda:centre()<8,"black animation frame")
            key("ctrl+space")
            wait(lambda:" of 2" in tool("getwindowname",w),"pause frame playback")
            frozen=centre()
            time.sleep(.32)
            assert centre()==frozen
            print("Automatic animation and pause passed",flush=True)
        finally:
            proc.terminate()

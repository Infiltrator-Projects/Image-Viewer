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
from gi.repository import Gdk, Gtk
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
    photos=root/"photos"
    photos.mkdir()
    for ext in ("avif","bmp","jpg","png","svg"):
        shutil.copyfile("build/fixtures/coast."+ext,photos/("coast."+ext))
    (photos/"coast.aaa").write_bytes(b"not a picture")
    for ext in ("avif","bmp","jpg","png","svg"):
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
                key("Right")
                wait(lambda:"coast.svg" in tool("getwindowname",w),"next picture")
                key("Left")
                wait(lambda:"coast.png" in tool("getwindowname",w),"previous picture")
                key("Home")
                wait(lambda:"coast.avif" in tool("getwindowname",w),"first supported picture")
                key("End","Left")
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
                for m in ("jpeg","png","bmp","avif","svg+xml"):
                    assert "image/"+m+"=image-viewer.desktop" in defaults.read_text(), defaults.read_text()
                assert "image/gif=image-viewer.desktop" not in defaults.read_text()
                print("Navigation, rotation, undo, redo, gallery, Save As, copy, properties, trash cancellation and desktop defaults passed",flush=True)
            except Exception:
                shot("failure-"+ext)
                raise
            finally:
                proc.terminate()

# Infiltrator Image Viewer

Open a picture or a folder, drop files into the window, or run `/Programs/image-viewer` with local paths. A single picture opens with its neighbours in natural filename order. Pass multiple files for a specific selection. Use **Edit → Preferences → Choose default image formats** to select the types this account opens with the viewer. Installation leaves desktop defaults alone.

## Pages and animation

The viewer plays timed sequences automatically. Untimed pages wait for **Ctrl+Page Up** or **Ctrl+Page Down**. Toggle **Go → Play Frames** with **Ctrl+Space** to pause a sequence for individual inspection or play a sequence with no timing information.

## Browsing

The shared [FileRequester](https://github.com/Infiltrator-Projects/FileRequester) shows folders and files recognised by installed Image v1 providers. Thumbnails and the main view use the same modules. Recognition uses the file contents, including for extensionless files. If no decoder is installed you can still browse folders. A recognised file may be damaged or use features its decoder cannot handle.

| Action | Shortcut |
| --- | --- |
| Open a picture or a folder | Ctrl+O or Ctrl+Shift+O |
| Previous, next, first, last | Left, Right, Home, End |
| Gallery and details pane | F9 and Ctrl+F9 |
| Zoom and pan | Mouse wheel or + and −, drag to pan |
| Actual size, best fit, fit width or height | Ctrl+0, F, W, H |
| Full screen and slideshow | F11 and F5 |
| Properties and print | Alt+Enter and Ctrl+P |
| Rotate right or left | Ctrl+R or Ctrl+Shift+R |
| Undo or redo | Ctrl+Z or Ctrl+Shift+Z |
| Save or Save As | Ctrl+S or Ctrl+Shift+S |
| Keyboard shortcuts | F1 |

Use Preferences to adjust the background, transparency, slideshow and browsing behaviour. The viewer accepts `--fullscreen`, `--slide-show`, `--open-folder` and `--disable-image-collection`. Full-resolution viewing supports up to 67,108,864 pixels with a maximum side of 65,535 pixels, subject to memory and the installed provider's own limits.

## Saving

Save As lists the writable extensions discovered at runtime. Enter a filename with the desired extension. Use Ctrl or Shift in the gallery to select multiple files and Save As to create numbered copies. A batch stops if an output already exists.

An unmodified same-format copy preserves the original bytes. To keep the original after editing, save to a new name. Rotation, flipping and conversion use the destination provider's writer. Re-encoding saves the displayed 8-bit pixels of one frame and leaves out metadata. JPEG is lossy and flattens transparency. The JPEG, PNG, BMP, GIF, TIFF, SVG and AVIF providers support writing from version 0.2.0. GIF reduces the palette to at most 256 colours. SVG embeds a lossless PNG of the displayed pixels. Exporting edits does not preserve editable paths or text. AVIF writes a lossless 8-bit still. Use an unedited same-format copy to keep every animation frame or page.

## Installation

The [native installer](https://github.com/Infiltrator-Projects/Image-Viewer/releases/latest) checks for FileRequester v1. If missing, it downloads FileRequester's own native installer, verifies its SHA-256 and runs it with the selected build profile and job count. It leaves image provider selection to the user. Build-only mode produces just the viewer package.

InfiltratorOS includes the viewer and FileRequester in its default installation. The portable viewer package installs independently. Direct file paths work without the requester. The existing GTK 3 window uses `/System/Libraries/FileRequester.so` for file and folder dialogs. Image providers live in `/System/Resources/DataTypes/Images`.

## Building and testing

Install `build-essential`, `pkg-config` and `libgtk-3-dev`, then run `make`. Run `make check` with the seven test providers listed in `tests/install-providers.sh`. For an alternate directory use `make check PROVIDERS=/absolute/path`. Tests retrieve checksummed pictures into the temporary build directory. No sample pictures are installed.

The public C interfaces and GTK 3 host adapter headers in `include/infiltratr` match [FileRequester 0.1.1](https://github.com/Infiltrator-Projects/FileRequester/tree/v0.1.1/include/infiltratr) and [Libraries 1.19.99](https://github.com/Infiltrator-Projects/Libraries/tree/6c8afb0a16d3aa74ee05d486f06afc63dd8b8ecf/include/infiltratr). Licensed under GPL-3.0-or-later.

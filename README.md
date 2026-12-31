# Image Viewer

Open local pictures with the installed InfiltratorOS Image v1 providers. The viewer shows the file name, image dimensions and the provider that decoded it.

## Opening a picture

Click **Open** or press **Ctrl+O**. The shared [FileRequester](https://github.com/Infiltrator-Projects/FileRequester) starts in Pictures and remembers the last folder for this session. Double-click a file, or type a path and press Enter. Escape leaves the current picture on screen.

You can also pass a file directly to `/Programs/image-viewer`. Each provider inspects the file contents, so an image can open without a filename extension. Choose image providers independently. The viewer opens with no format preselected and discovers installed modules each time you open a picture.

## Installation

The standalone [native installer](https://github.com/Infiltrator-Projects/Image-Viewer/releases/latest) checks for the FileRequester v1 entry point. If the library is missing, the installer downloads FileRequester’s own `.run`, verifies its SHA-256 and runs it with the selected profile and job count. You can use the viewer without installing InfiltratorOS. Image format providers are separate.

InfiltratorOS selects both native installers by default. From 1.0.181 a custom viewer selection also includes FileRequester. Its build-only invocation produces only Image Viewer. The portable viewer package also installs independently. Direct file paths work without FileRequester. The Open button looks for the library each time you use it.

The existing GTK 3 window presents the shared requester's controls. The requester opens from `/System/Libraries/FileRequester.so`. The viewer scans `/System/Resources/DataTypes/Images` for decoders on each open and asks the matching module for a preview up to 2048 pixels on the longer edge.

## Building and testing

Install `build-essential`, `pkg-config` and `libgtk-3-dev`, then run `make`. The public C interface and GTK 3 host adapter headers in `include/infiltratr` match [FileRequester 0.1.0](https://github.com/Infiltrator-Projects/FileRequester/tree/v0.1.0/include/infiltratr). Run `make check` with the three 0.1.0 image modules installed. For another module directory use `make check PROVIDERS=/absolute/path`.

The Image v1 and graphics headers come from [Libraries 1.19.99](https://github.com/Infiltrator-Projects/Libraries/tree/6c8afb0a16d3aa74ee05d486f06afc63dd8b8ecf/include/infiltratr). Licensed under GPL-3.0-or-later.

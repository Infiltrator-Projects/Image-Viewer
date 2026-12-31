# Image Viewer

A small InfiltratorOS application for trying the installed Image v1 providers. The window shows the provider name, the loaded module and the image dimensions.

Install either the portable `.deb` or the native `.run` from [Releases](https://github.com/Infiltrator-Projects/Image-Viewer/releases/latest). Start **Image Viewer** from the applications menu or launch `/Programs/image-viewer`. InfiltratorOS 1.0.178 installs the three sample modules by default.

## Quick test

The initial JPEG sample shows a dark left half and a light right half. Choose **PNG** to reverse the contrast or **SVG** to try the two midtones. Each button sends a short test record through the same provider lookup and rendering code as **Open**. The three 0.0.2 providers recognise only these test records. Ordinary photos and drawings require providers with real decoders.

Press **Ctrl+O** to open a local file. You can also pass a path on the command line. This example exercises the PNG sample provider with two different grey values.

```sh
printf 'sample-image-png\n\020\220' > /tmp/viewer.sample
/Programs/image-viewer /tmp/viewer.sample
```

## How it works

The viewer scans `/System/Resources/DataTypes/Images` on each open. It asks each valid `infiltratr_image_provider_v1` table to probe the bytes, opens the matching reader, renders to an ARGB surface and closes the reader before unloading the module. GTK displays those pixels. The longest edge of the preview is limited to 2048 pixels. The viewer never guesses a decoder from the filename.

## Build

Install `build-essential`, `pkg-config` and `libgtk-3-dev`, then run `make` and `./build/image-viewer`. Run `make check` with the three sample modules installed. An alternate test directory can be passed to the test binary with `make check PROVIDERS=/absolute/path`.

The two public ABI headers are from [Libraries 1.19.99](https://github.com/Infiltrator-Projects/Libraries/tree/6c8afb0a16d3aa74ee05d486f06afc63dd8b8ecf/include/infiltratr). This application is licensed under GPL-3.0-or-later.

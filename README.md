# Image Viewer

Launch Image Viewer from Graphics or the file manager. Choose File → Open, press Ctrl+O or drop pictures or a folder anywhere on the viewer. The viewer displays the selected picture while it finds neighbouring pictures in the background. The application uses a local X11 or XWayland display. The viewer specifies which actions belong to File, Edit, View, Go, Help and the right-click menu. [GadTools](https://github.com/Infiltrator-Projects/GadTools) supplies standard menu labels and shortcuts and lays out the menus, toolbar and dialog controls. The toolbar editor, tooltips and Keyboard Shortcuts window use the same entries as the menus. [Intuition](https://github.com/Infiltrator-Projects/Intuition) manages the windows, drawing, keyboard and pointer events.

Image Viewer calls `AslRequest` in `asl.so` for the graphical Open, Select Folder and Save As windows. The viewer passes file recognition and preview pixels from installed Infiltrator image providers. Double-click a folder to browse it or choose Select Folder to open its pictures. Choose Slideshow to play them.

Use Save As to keep the original or convert to a format with an installed writer. Select several thumbnails to export numbered copies. Print sends a PDF to a configured local print queue or saves a PDF. Open With, Open Containing Folder and Set as Desktop Background use the desktop's file manager and desktop services.

The installer builds Image Viewer from this repository alone. It installs only the program and its launcher. The viewer loads `intuition.so` and `gadtools.so` at runtime and opens `asl.so` on request. Intuition uses `graphics.so` for the menu backgrounds and other drawing operations. Picture providers remain separate.

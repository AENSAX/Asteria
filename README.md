<div align="center">
  <img src="resources/images/logo.png" alt="Asteria" width="640" />
</div>

Asteria is a local media library for Windows, built with C++20, Qt Quick, and SQLite.

## Features

- Image import from files, folders, and browser drag-and-drop, with previews and duplicate detection
- Thumbnail grid and detail views, with filters, custom ordering, and Boolean tag search
- Namespaced tags, artist profiles, source URLs, content ratings, and batch editing
- Recycle bin, restore, original-file export, and drag-out from image previews
- On-device image tagging and rating with PixAI and WD models, with optional Chinese tag translation
- Custom colors, fonts, and storage locations
- Browser companion for capturing source page URLs and a local MCP interface for library access

## Deployment

Requires Windows x64, Visual Studio 2022 with the C++ toolchain, CMake 3.21+, and Qt 6.5+ for MSVC x64 with Quick, Quick Controls 2, SQL, Multimedia, Widgets, and Network. Replace the example Qt path with your installation path.

```powershell
$qt = 'E:/Qt/6.5.2/msvc2019_64'
cmake -S . -B build -G 'Visual Studio 17 2022' -A x64 "-DCMAKE_PREFIX_PATH=$qt"
cmake --build build --config Release
cmake --build build --config Release --target Asteria_qmllint
& "$qt/bin/windeployqt.exe" --release --no-translations --qmldir ./qml ./build/Release/Asteria.exe
Start-Process -FilePath ./build/Release/Asteria.exe
```

CMake downloads the pinned ONNX Runtime and DirectML SDKs on first configuration. Model weights download on demand when you enable AI features. Run `windeployqt` again when Qt dependencies change.

### Windows packages

Build the portable ZIP and installer with PowerShell 7 and Inno Setup 7. Replace the CRT, Qt documentation, and compiler paths with your local paths.

```powershell
pwsh -File ./packaging/windows/build-release.ps1 -QtDirectory $qt -RuntimeDirectory 'C:/Path/To/Microsoft.VC143.CRT' -QtDocumentationDirectory 'E:/Qt/Docs/Qt-6.5.2'
pwsh -File ./packaging/windows/build-installer.ps1 -Compiler 'C:/Path/To/InnoSetup/ISCC.exe'
```

The scripts write packages and SHA-256 checksums to `dist/`. Extract the whole portable ZIP before running `Asteria.exe`. Installation and upgrades preserve library data. Uninstall also keeps it by default.

## Library data

The default library is `%LOCALAPPDATA%\Asteria\Asteria\library`. SQLite stores metadata, and the library keeps byte-for-byte copies of imported images. You can move the originals and thumbnail directories from the storage settings. Use `--library` to open or create a separate library.

```powershell
./build/Release/Asteria.exe --library 'E:/AsteriaScratch'
```

This source tree uses library format 5 and refuses other formats without modifying them. Earlier 0.1.6 packages built with format 3 should only be used with their matching libraries.

## Integrations

**Asteria Companion** adds the current page URL when you drag an image into Asteria. In Chrome or Edge, enable Developer mode and load [`browser/companion`](browser/companion/) as an unpacked extension. Reload open pages after installation. [Extension documentation](browser/companion/README.md)

**Local MCP** lets clients search the library, view image previews and metadata, list tags, and edit tags, sources, or ratings. Point your MCP client at `AsteriaMcp.exe` in the same directory as `Asteria.exe`.

```json
{
  "mcpServers": {
    "asteria": {
      "command": "E:/Path/To/Asteria/AsteriaMcp.exe",
      "args": []
    }
  }
}
```

For a separate library, use `"args": ["--library", "E:/AsteriaScratch"]`. Use the same path in the desktop app. For metadata updates, pass the current `revision` returned by `get_file`.

See the [development guide](DEVELOPMENT.md) for architecture, data formats, and verification notes.

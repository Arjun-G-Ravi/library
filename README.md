# Library

A native, offline PDF and EPUB library for Linux. The desktop interface uses Qt Quick, MuPDF renders documents, and SQLite stores the catalog and reading history. The app has no server, account, or network requirements.

## Build on Arch Linux

Install the development and runtime packages if needed.

```fish
sudo pacman -S --needed base-devel cmake ninja qt6-base qt6-declarative qt6-svg libmupdf libzip sqlite
```

Use a release build with the packaged MuPDF C++ bindings. The app has been tested with Qt 6.12 and MuPDF 1.28 on Arch Linux.

```fish
cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-release -j4
ctest --test-dir build-release --output-on-failure
./build-release/library
```

To install the executable, desktop entry, icon and license just for your account, run `cmake --install build-release --prefix ~/.local`. Your desktop session needs `~/.local/bin` on its PATH for the launcher.

## Use the library

- Drop files or a folder into the window. You can also click **Import folder** on the empty shelf or choose **Add books → Import folder…** at any time. Library copies PDFs and EPUBs from the folder and its subfolders, skips identical files and leaves the originals in place.
- Click a cover to read. Right-click a book for metadata, cover replacement, tags, collections, status and favorites. Select more books by clicking them while selection is active. Escape clears the selection.
- Create a collection with the **+** beside Collections. Removing a collection keeps the books. Removing a book deletes its managed copy, bookmarks and highlights after confirmation.
- Search the library by metadata, tag, collection or highlighted passage. **Highlights** shows individual passages and opens them in context. To search the text of a whole book, open it first.
- In a PDF, select text and choose a highlight color. Click an existing highlight to recolor or delete it. Highlights stay in the app. PDF files are never edited.
- The reader sidebar provides the outline, bookmarks, PDF thumbnails and highlights. The zoom percentage opens PDF fitting options. In EPUBs, **Aa** controls typeface, size, line spacing, margins and paper color.
- Use the theme control at the bottom of the library sidebar to cycle through system, light and dark appearance.

| Key | Action |
| --- | --- |
| Ctrl+O | Choose books to import from the library |
| Ctrl+F | Search the library or open book |
| Ctrl+L | Return to the shelf |
| Ctrl+B | Toggle a bookmark |
| Ctrl+H | Highlight selected PDF text in yellow |
| Ctrl+C | Copy selected text |
| Ctrl++ / Ctrl+- / Ctrl+0 | Zoom or change EPUB font size, then reset |
| Left / Right or Page Up / Page Down | Previous or next page |
| F11 | Toggle fullscreen |
| Escape | Dismiss selection, search, panels or fullscreen, then return to the shelf |

## Data and compatibility

Back up the entire `$XDG_DATA_HOME/library` directory (usually `~/.local/share/library`) with the app closed. It contains `library.db`, managed books and PNG covers. Settings are under `$XDG_CONFIG_HOME/library/settings.ini` (usually `~/.config/library/settings.ini`).

Use DRM-free reflowable EPUBs and unencrypted PDFs. Complex EPUB 3 and fixed-layout content can render differently. EPUB positions use the chapter and a text offset, so a passage may shift within the page when text reflows. PDF selection needs a text layer. There is no OCR or EPUB highlighting. Page rendering, imports and in-book searches run in the background. Initial layout and pagination of large documents can take time.

Tests generate their own local books in temporary directories. CTest uses the Qt offscreen platform. To exercise a real Wayland window that closes after testing, run `env QT_QPA_PLATFORM=wayland ./build-release/library_tests desktop`.

## License

GNU AGPL version 3 or later. See [LICENSE](LICENSE).

# Sketch

Standalone canvas, image, and PDF annotator for Omarchy. Built with C++ and Qt Quick to sketch architecture diagrams or mark up screenshots and PDFs with a mouse, trackpad, or graphics tablet (including pressure sensitivity and stylus eraser detection), then copy a PNG straight to the clipboard or save atomically.

![Sketch](screenshot.png)

## Features

- **Stylus & diagram tools:** Pressure-sensitive pen, highlighter, straight arrow, rounded box, and layer-safe eraser (automatically activates when flipping a supported stylus to its eraser end).
- **Blank canvas or document overlay:** Switch between paper, dot grid, and dark board, or open PNG/JPEG/WebP images, paste directly from clipboard (`Ctrl+V`), or annotate multi-page PDFs (rendered via `poppler`/`pdftoppm`).
- **One-keystroke export:** Press `Space` or `Ctrl+C` to copy the composited PNG to the clipboard, or `Ctrl+S` to save atomically via the desktop portal file chooser.
- **Native Omarchy integration:** Follows the active Omarchy theme (light or dark), Hyprland window rounding, and system language live.

## Shortcuts

| Keys | Action |
| --- | --- |
| `1` – `5` | Pen, Highlight, Arrow, Box, Eraser |
| `Space` / `Ctrl+C` | Copy PNG to clipboard |
| `Ctrl+S` | Save PNG |
| `O` | Open image or PDF |
| `Ctrl+V` | Paste image from clipboard |
| `N` | New blank canvas |
| `B` | Cycle blank canvas background (Paper / Grid / Dark) |
| `[` / `]` | Previous / next PDF page |
| `Ctrl+Z` / `Ctrl+Shift+Z` | Undo / redo |
| `Ctrl+K` | Clear current page |
| `?` | Show or hide shortcuts |
| `Q` | Quit |

## Build & Install

```bash
./bin/build
./bin/test
cmake --install build --prefix ~/.local
```

Requires Qt 6 (`qt6-base`, `qt6-declarative`, `qt6-svg`, `qt6-wayland`) and `poppler` (`pdftoppm`, `pdfinfo`) for PDF annotation.

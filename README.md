# Sketch

Standalone canvas, image, and PDF annotator for Omarchy. Built with C++ and Qt Quick to sketch diagrams or mark up screenshots and PDFs with a mouse, trackpad, or graphics tablet (including pressure sensitivity and stylus eraser detection), then copy a PNG straight to the clipboard or save atomically.

![Sketch](screenshot.png)

## Features

- **Stylus & diagram tools:** Pressure-sensitive pen (`F`), highlighter (`H`), arrow (`A`), box (`R`), and layer-safe eraser (`E`, or flip a supported stylus to its eraser end).
- **Blank canvas or document overlay:** Switch between paper, dot grid, and dark board (`B`), cycle blank aspect ratios (`16:10`, `16:9`, `4:3`, `3:2`, `1:1` via `X`), flip between landscape and portrait (`O`), drag-and-drop or open PNG/JPEG/WebP images and multi-page PDFs (`Ctrl+O`), paste from clipboard (`Ctrl+V`), or reset back to a blank canvas anytime (`Ctrl+N` / **Blank**).
- **Bounded sheet drawing:** Strokes stay strictly within the active sheet or document boundaries — dragging outside the edges never scribbles along margins.
- **One-keystroke export:** Press `Space` or `Ctrl+C` to copy the composited PNG to the clipboard, or `Ctrl+S` to save atomically via the desktop portal file chooser.
- **Native Omarchy integration:** Follows the active Omarchy theme (light or dark), Hyprland window rounding, and system language live.

## Shortcuts

| Keys | Action |
| --- | --- |
| `F` / `H` / `A` / `R` / `E` | Pen, Highlight, Arrow, Box, Eraser |
| `1` – `7` | Color swatch |
| `C` | Custom HSV + hex color picker |
| `[` / `]` | Smaller / larger stroke (`XS`, `S`, `M`, `L`, `XL`) |
| `O` | Flip portrait / landscape |
| `X` | Cycle blank aspect ratio (`16:10`, `16:9`, `4:3`, `3:2`, `1:1`) |
| `B` | Cycle blank background (Paper / Grid / Dark) |
| `Ctrl+N` | Reset to blank canvas |
| `Ctrl+O` | Open image or PDF |
| `Ctrl+V` | Paste image from clipboard |
| `PgUp` / `PgDn` | Previous / next PDF page |
| `Ctrl+Z` / `Ctrl+Shift+Z` | Undo / redo |
| `Ctrl+K` | Clear current page |
| `Space` / `Ctrl+C` | Copy PNG to clipboard |
| `Ctrl+S` | Save PNG |
| `?` | Show or hide keyboard shortcuts |
| `Q` / `Ctrl+Q` | Quit |

## Build & Install

```bash
./bin/build
./bin/test
cmake --install build --prefix ~/.local
```

Requires Qt 6 (`qt6-base`, `qt6-declarative`, `qt6-svg`, `qt6-wayland`) and `poppler` (`pdftoppm`, `pdfinfo`) for PDF annotation.

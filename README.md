# ajita

A terminal Markdown renderer with inline image support.

Render Markdown beautifully in your terminal, including images using half-block characters for high-resolution display.

## Features

- **GFM Support** – Full GitHub Flavored Markdown rendering
- **Inline Images** – Display images using half-block characters (▀) for 2x vertical resolution
- **True Color** – 16.7 million color support
- **Tables** – Properly aligned table rendering
- **GitHub Alerts** – NOTE, TIP, WARNING, CAUTION support
- **Lightweight** – Pure C with minimal dependencies

## Build

```bash
git clone https://github.com/rxxuzi/ajita
cd ajita
make
```

### Dependencies

Download the stb libraries to `lib/`:

```bash
cd lib
curl -LO https://raw.githubusercontent.com/nothings/stb/master/stb_image.h
curl -LO https://raw.githubusercontent.com/nothings/stb/master/stb_image_resize2.h
```

Or download manually from [stb repository](https://github.com/nothings/stb).

## Usage

```bash
# Render Markdown file
ajita README.md

# Display image
ajita image.png

# Read from stdin
cat document.md | ajita

# Multiple files
ajita file1.md file2.md
```

### Options

| Option | Description |
|--------|-------------|
| `-h, --help` | Show help message |
| `-v, --version` | Show version |
| `-w, --width <N>` | Set maximum image width |

## Supported Syntax

### Text Formatting

- **Bold** (`**text**`)
- *Italic* (`*text*`)
- ~~Strikethrough~~ (`~~text~~`)
- `Inline Code`

### Block Elements

- Headers (H1–H6)
- Fenced code blocks with syntax highlighting
- Blockquotes
- Tables with alignment
- Ordered, unordered, and task lists
- Horizontal rules

### Special Elements

- Links: `[text](url)`
- Images: `![alt](path)`
- Footnotes: `[^1]`
- GitHub Alerts: `> [!NOTE]`

## Image Rendering

Images are rendered using half-block characters, displaying two vertical pixels per character:

```
▀  ← Foreground color: top pixel
     Background color: bottom pixel
```

**Supported formats:** PNG, JPG, JPEG, BMP, GIF, TGA, PPM

## License

This project is released into the **Public Domain** under the [Unlicense](UNLICENSE).

### Third-party Licenses

- [stb](https://github.com/nothings/stb) – Public Domain / MIT License

## Acknowledgments

- [stb](https://github.com/nothings/stb) by Sean Barrett
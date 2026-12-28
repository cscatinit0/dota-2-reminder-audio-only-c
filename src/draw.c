// Colors, fonts and pictures: night blue, teal and gold, like Oracle. Everything is drawn in a bitmap in memory.
#pragma once
#include "win.c"

typedef unsigned int Color; // 0xRRGGBB

constexpr Color BACK = 0x0c1522; // window
constexpr Color PANEL = 0x111f30; // table, fields
constexpr Color STRIPE = 0x15263a; // every second row
constexpr Color HOVER = 0x1f3b52;
constexpr Color LINE = 0x26405a; // borders
constexpr Color INK = 0xdce8ea; // text
constexpr Color WHITE = 0xffffff;
constexpr Color DIM = 0x7f95a5; // help
constexpr Color FAINT = 0x546879; // disabled and ended rules
constexpr Color DAY_TITLE = 0xfff0bf; // gold is too dark on the day banner
constexpr Color GOLD = 0xdcb765;
constexpr Color GOLD_HOVER = 0xf0d28a;
constexpr Color TEAL = 0x63dfe4;
constexpr Color SELECTED = 0x1d5563;
constexpr Color SELECTED_DIM = 0x8fa9b3; // text of a selected row that is off
constexpr Color RED = 0xff7a70;
constexpr Color MUTED = 0x5a2730;
constexpr Color MUTED_HOVER = 0x74323d;

typedef enum { FONT_TEXT, FONT_HEADING, FONT_TITLE, FONT_CAPTION, FONT_TIP, FONTS } Font;
static HFONT fonts[FONTS];

/// Consolas is part of Windows. Its license does not allow to put the font file in the project or the exe.
static void load_fonts(void) {
    static const struct { int size, weight; } STYLES[FONTS] = {{16, 400}, {16, 700}, {29, 700}, {13, 700}, {15, 400}};
    for (int i = 0; i < FONTS; i++) {
        fonts[i] = CreateFontW(-STYLES[i].size, 0, 0, 0, STYLES[i].weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
            CLEARTYPE_QUALITY, 0, L"Consolas");
    }
}

/// Color for Windows, it wants blue first.
static COLORREF windows_color(Color color) { return RGB(color >> 16 & 255, color >> 8 & 255, color & 255); }

/// Color between two colors. part 0 = color, 1 = other.
static Color mix(Color color, Color other, double part) {
    Color result = 0;
    for (int shift = 0; shift <= 16; shift += 8) {
        double a = color >> shift & 255, b = other >> shift & 255;
        result |= (Color)(a + (b - a) * part + 0.5) << shift;
    }
    return result;
}

static RECT rect(int left, int top, int right, int bottom) { return (RECT){left, top, right, bottom}; }

static bool contains(RECT r, int x, int y) { return x >= r.left && x < r.right && y >= r.top && y < r.bottom; }

/// The part that is in both. It can be empty.
static RECT overlap(RECT a, RECT b) {
    return rect(max(a.left, b.left), max(a.top, b.top), min(a.right, b.right), min(a.bottom, b.bottom));
}

static bool is_empty(RECT r) { return r.left >= r.right || r.top >= r.bottom; }

/// This and 1 pixel around it.
static RECT with_border(RECT r) { return rect(r.left - 1, r.top - 1, r.right + 1, r.bottom + 1); }

typedef struct { int width, height; Color *pixels; } Picture; // 0xAARRGGBB

/// Read a .png in memory with the image library of Windows. The pictures are inside the exe, so they are always right.
static Picture read_picture(const unsigned char *data, size_t size) {
    Picture picture = {};
    IWICImagingFactory *factory = NULL;
    IWICStream *stream = NULL;
    IWICBitmapDecoder *decoder = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICBitmapSource *source = NULL;
    UINT width, height;
    if (SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_ALL, &IID_IWICImagingFactory,
            (void **)&factory))
        && SUCCEEDED(IWICImagingFactory_CreateStream(factory, &stream))
        && SUCCEEDED(IWICStream_InitializeFromMemory(stream, (BYTE *)data, (DWORD)size))
        && SUCCEEDED(IWICImagingFactory_CreateDecoderFromStream(factory, (IStream *)stream, NULL,
            WICDecodeMetadataCacheOnDemand, &decoder))
        && SUCCEEDED(IWICBitmapDecoder_GetFrame(decoder, 0, &frame))
        && SUCCEEDED(WICConvertBitmapSource(&GUID_WICPixelFormat32bppBGRA, (IWICBitmapSource *)frame, &source))
        && SUCCEEDED(IWICBitmapSource_GetSize(source, &width, &height))) {
        Color *pixels = make(width * height * sizeof(Color));
        if (SUCCEEDED(IWICBitmapSource_CopyPixels(source, NULL, width * 4, width * height * 4, (BYTE *)pixels))) {
            picture = (Picture){(int)width, (int)height, pixels};
        } else {
            free(pixels);
        }
    }
    if (source) IWICBitmapSource_Release(source);
    if (frame) IWICBitmapFrameDecode_Release(frame);
    if (decoder) IWICBitmapDecoder_Release(decoder);
    if (stream) IWICStream_Release(stream);
    if (factory) IWICImagingFactory_Release(factory);
    return picture;
}

/// Bitmap in memory for the whole window. Drawing changes only the pixels inside `clip`.
static struct {
    HDC dc;
    HBITMAP bitmap;
    HGDIOBJ old_bitmap;
    Color *pixels;
    int width, height;
    RECT clip;
} canvas;

/// Make a new bitmap with this size.
static void resize_canvas(int width, int height) {
    if (canvas.dc) {
        SelectObject(canvas.dc, canvas.old_bitmap);
        DeleteObject(canvas.bitmap);
        DeleteDC(canvas.dc);
    }
    canvas.width = max(width, 1);
    canvas.height = max(height, 1);
    canvas.clip = rect(0, 0, canvas.width, canvas.height);
    // negative height = first row on top
    BITMAPINFO info = {{.biSize = sizeof(BITMAPINFOHEADER), .biWidth = canvas.width, .biHeight = -canvas.height,
        .biPlanes = 1, .biBitCount = 32}};
    void *pixels = NULL;
    canvas.dc = CreateCompatibleDC(NULL);
    canvas.bitmap = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, &pixels, NULL, 0);
    canvas.pixels = checked(pixels);
    canvas.old_bitmap = SelectObject(canvas.dc, canvas.bitmap);
    SetBkMode(canvas.dc, TRANSPARENT);
}

static void set_clip(RECT area) {
    canvas.clip = overlap(area, rect(0, 0, canvas.width, canvas.height));
    if (is_empty(canvas.clip)) canvas.clip = rect(0, 0, 0, 0); // Windows would swap the sides
    SelectClipRgn(canvas.dc, NULL);
    IntersectClipRect(canvas.dc, canvas.clip.left, canvas.clip.top, canvas.clip.right, canvas.clip.bottom);
}

static bool is_shown(RECT area) { return !is_empty(overlap(area, canvas.clip)); }

/// First pixel of a row in the bitmap.
static Color *pixel_row(int y) { return canvas.pixels + (size_t)y * canvas.width; }

static void fill(RECT wanted, Color color) {
    RECT area = overlap(wanted, canvas.clip);
    for (int y = area.top; y < area.bottom; y++) {
        Color *row = pixel_row(y);
        for (int x = area.left; x < area.right; x++) row[x] = color;
    }
}

/// Bring everything in this area closer to one color. part 0 = no change, 1 = only this color.
static void fade(RECT wanted, Color color, double part) {
    RECT area = overlap(wanted, canvas.clip);
    for (int y = area.top; y < area.bottom; y++) {
        Color *row = pixel_row(y);
        for (int x = area.left; x < area.right; x++) row[x] = mix(row[x], color, part);
    }
}

/// Border of 1 pixel.
static void draw_frame(RECT area, Color color) {
    fill(rect(area.left, area.top, area.right, area.top + 1), color);
    fill(rect(area.left, area.bottom - 1, area.right, area.bottom), color);
    fill(rect(area.left, area.top, area.left + 1, area.bottom), color);
    fill(rect(area.right - 1, area.top, area.right, area.bottom), color);
}

/// Draw one small picture out of a sheet.
static void draw_part(const Picture *picture, RECT from, int x, int y) {
    RECT area = overlap(rect(x, y, x + from.right - from.left, y + from.bottom - from.top), canvas.clip);
    for (int row = area.top; row < area.bottom; row++) {
        const Color *source = picture->pixels + (from.top + row - y) * picture->width + from.left - x;
        Color *line = pixel_row(row);
        for (int column = area.left; column < area.right; column++) {
            Color new = source[column];
            int alpha = new >> 24;
            if (alpha == 255) line[column] = new & 0xffffff;
            else if (alpha > 0) line[column] = mix(line[column], new & 0xffffff, alpha / 255.0);
        }
    }
}

static void draw_picture(const Picture *picture, int x, int y) {
    draw_part(picture, rect(0, 0, picture->width, picture->height), x, y);
}

/// Thick line with round ends and smooth edges. A circle if both ends are the same.
static void draw_round_line(double x1, double x2, double y, double radius, Color color) {
    RECT area = overlap(rect((int)(x1 - radius) - 1, (int)(y - radius) - 1, (int)(x2 + radius) + 2,
        (int)(y + radius) + 2), canvas.clip);
    for (int row = area.top; row < area.bottom; row++) {
        for (int column = area.left; column < area.right; column++) {
            double px = column + 0.5, py = row + 0.5;
            double distance = hypot(px - fmin(fmax(px, x1), x2), py - y);
            Color *pixel = &pixel_row(row)[column];
            *pixel = mix(*pixel, color, fmin(fmax(radius + 0.5 - distance, 0.0), 1.0));
        }
    }
}

/// Small triangle that points down, or up.
static void draw_arrow(int x, int y, bool up, Color color) {
    for (int i = 0; i < 4; i++) {
        int row = up ? y + 3 - i : y + i;
        fill(rect(x - 3 + i, row, x + 4 - i, row + 1), color);
    }
}

/// Small triangle that points left, or right.
static void draw_side_arrow(int x, int y, bool left, Color color) {
    for (int i = 0; i < 4; i++) {
        int column = left ? x + 3 - i : x + i;
        fill(rect(column, y - 3 + i, column + 1, y + 4 - i), color);
    }
}

/// One line of text, in the middle of the height of `area`. Text outside of `area` is cut. `align` = DT_LEFT, DT_RIGHT.
static void draw_text(const char *text, RECT area, Font font, Color ink, UINT align) {
    if (!*text || !is_shown(area)) return;
    wchar_t *words = wide(text);
    HGDIOBJ old = SelectObject(canvas.dc, fonts[font]);
    SetTextColor(canvas.dc, windows_color(ink));
    DrawTextW(canvas.dc, words, -1, &area, align | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    SelectObject(canvas.dc, old);
    GdiFlush(); // Windows must be ready before we change pixels again
    free(words);
}

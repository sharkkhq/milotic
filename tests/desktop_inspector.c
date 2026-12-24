#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Compare the Studio header before and after inspection, including both 10pt arcs. */
static FILE *frame(const char *path, int *width, int *height) {
    FILE *f = fopen(path, "rb");
    assert(f && fscanf(f, "P6 %d %d 255", width, height) == 2 && fgetc(f) == '\n');
    return f;
}

int main(int argc, char **argv) {
    assert(argc == 5);
    int w, h, iw, ih;
    FILE *base = frame(argv[1], &w, &h);
    FILE *inspected = frame(argv[2], &iw, &ih);
    assert(w == iw && h == ih && w > 20 && h > 36);
    int outline = 0, dock = 0;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            unsigned char a[3], b[3];
            assert(fread(a, 1, 3, base) == 3 && fread(b, 1, 3, inspected) == 3);
            if (!memcmp(a, b, 3)) continue;
            int edge = x < w / 2 ? x : w - x - 1;
            if (edge < 10 && y < 10) {
                int dx = 19 - 2 * edge, dy = 19 - 2 * y;
                assert(dx * dx + dy * dy <= 400);
            }
            if (y < 3 && edge >= 10) outline++;
            if (y > h / 2) dock++;
        }
    }
    assert(outline > w / 2 && dock > w * h / 8);
    fclose(base);
    fclose(inspected);

    /* The app must reflow exactly as in a shorter window, not be covered by tools. */
    FILE *docked = frame(argv[3], &iw, &ih);
    FILE *app = frame(argv[4], &w, &h);
    assert(iw == w && ih > h);
    for (int y = 0; y < ih; y++) {
        for (int x = 0; x < iw; x++) {
            unsigned char a[3], b[3];
            assert(fread(a, 1, 3, docked) == 3);
            if (y < h) {
                assert(fread(b, 1, 3, app) == 3 && !memcmp(a, b, 3));
            } else if (y == h || y == ih - 1) {
                assert(a[0] < a[1] && a[1] < a[2] && a[2] < 100);
            }
        }
    }
    fclose(app);
    fclose(docked);
    return 0;
}

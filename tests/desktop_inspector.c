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
    assert(argc == 8);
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
    for (int side = 3; side < argc; side++) {
        if (side == 4) continue;
        base = frame(argv[1], &w, &h);
        FILE *view = frame(argv[side], &iw, &ih);
        assert(iw == w && ih == h);
        int changed = 0;
        for (int y = 0; y <= 36; y++) {
            for (int x = 0; x < w; x++) {
                unsigned char a[3], b[3];
                assert(fread(a, 1, 3, base) == 3 && fread(b, 1, 3, view) == 3);
                if (y < 36) assert(!memcmp(a, b, 3));
                else if (memcmp(a, b, 3)) changed++;
            }
        }
        assert(changed == (side == 3 ? 0 : side == 5 ? w : w * 2 / 5));
        fclose(view);
        fclose(base);
    }

    /* Only the gradient span and bottom corner mask differ from a shorter window. */
    FILE *docked = frame(argv[3], &iw, &ih);
    FILE *app = frame(argv[4], &w, &h);
    assert(iw == w && ih > h);
    for (int y = 0; y < ih; y++) {
        for (int x = 0; x < iw; x++) {
            unsigned char a[3], b[3];
            assert(fread(a, 1, 3, docked) == 3);
            if (y < h) {
                assert(fread(b, 1, 3, app) == 3);
                if (y < h - 10 || (x >= 10 && x < w - 10)) {
                    for (int c = 0; c < 3; c++) assert(a[c] - b[c] >= -4 && a[c] - b[c] <= 4);
                }
            }
        }
    }
    fclose(app);
    fclose(docked);
    return 0;
}

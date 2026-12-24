#include "milotic_virtual.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { ROOM = 32, HEIGHT = 160 };
static const char *lines[] = {"short", "a longer record with enough words to wrap when the viewport narrows"};
typedef struct log_model {
    int base, selected, measured, reads, sizes[2], fail;
    milotic_row_field_t fields[ROOM][2];
} log_model_t;

static int32_t measure(void *data, int32_t i, int32_t width) {
    log_model_t *m = data;
    ++m->measured;
    assert(width > 0);
    return m->sizes[(m->base + i) & 1];
}

static uint32_t read_row(void *data, int32_t i, milotic_row_t *out) {
    log_model_t *m = data;
    if (m->fail) return MILOTIC_ERR_ROW_BINDING;
    int key = m->base + i;
    const char *line = lines[key & 1];
    assert(m->reads < ROOM);
    milotic_row_field_t *f = m->fields[m->reads++];
    f[0] = (milotic_row_field_t){"line", 4, {.kind=MILOTIC_STRING, .text=line, .len=strlen(line)}};
    f[1] = (milotic_row_field_t){"selected", 8, {.kind=MILOTIC_BOOL, .number=key == m->selected}};
    *out = (milotic_row_t){key, 2, f};
    return MILOTIC_OK;
}

static void run(int count, const void *font, size_t bytes) {
    size_t size = milotic_footprint(NULL);
    void *arena = malloc(size), *scratch = malloc(size);
    milotic_ctx_t *ctx = milotic_init(arena, size, NULL), *tpl = milotic_init(scratch, size, NULL);
    assert(ctx && tpl && !milotic_load_fonts_glyf(ctx, font, bytes));
    assert(!milotic_load_uiml(ctx, "<window><scroll id=\"log\"/></window>", 0, NULL));
    assert(!milotic_load_uiml(tpl, "<button on-click=\"choose\"><label id=\"line\" bind-text=\"line\"/><switch id=\"mark\" bind-checked=\"selected\"/></button>", 0, NULL));
    assert(!milotic_load_css(ctx, "window { padding: 0; } scroll { height: 180pt; padding: 10pt; } button { padding: 0; } label { text-overflow: wrap; pointer-events: none; } switch { pointer-events: none; }", 0, NULL));
    int id = milotic_find(ctx, "log", 0), width = 300;
    uint64_t now = 1;
    milotic_tick(ctx, width + 20, HEIGHT + 20, now++);
    log_model_t m = {.selected = 401};
    milotic_provider_t provider = {&m, measure, read_row};
    int32_t *bit = malloc((count + 2) * sizeof *bit), offsets[ROOM+1];
    milotic_row_t rows[ROOM];
    milotic_virtual_t v;
    assert(!milotic_virtual_init(&v, bit, count+2, rows, offsets, ROOM, 2));
    v.follow_tail = 1;
    int old_long = 0;
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i < 2; ++i) {
            m.sizes[i] = milotic_wrapped_height(ctx, id, lines[i], strlen(lines[i]), width + 20);
            assert(m.sizes[i] > 20);
        }
        m.reads = m.measured = 0;
        assert(!milotic_virtual_refresh(&v, ctx, id, tpl, &provider, count, 0, width, HEIGHT, 0, 0, NULL));
        milotic_tick(ctx, width + 20, HEIGHT + 20, now++);
        assert(m.measured == count);
        if (pass) break;
        old_long = m.sizes[1];
        int total = count/2 * (m.sizes[0] + m.sizes[1]);
        assert(milotic_get_scroll_y(ctx, id) == total - HEIGHT);
        int last = milotic_find_row(ctx, id, count-1, NULL, 0);
        uint64_t handle = milotic_node_handle(ctx, last);
        milotic_rect_t rect;
        assert(handle && milotic_get_node_rect(ctx, last, &rect) && rect.y + rect.h == HEIGHT + 10);
        m.reads = m.measured = 0;
        ++count;
        assert(!milotic_virtual_refresh(&v, ctx, id, tpl, &provider, count, 0, width, HEIGHT, 0, 0, NULL));
        milotic_tick(ctx, width + 20, HEIGHT + 20, now++);
        assert(milotic_get_scroll_y(ctx, id) == total + m.sizes[0] - HEIGHT);
        assert(m.measured == 1 && m.reads == v.live && v.live <= HEIGHT / m.sizes[0] + 3);
        int nodes = 0;
        for (int i = 0; i < 1024; ++i) nodes += milotic_node_handle(ctx, i) != 0;
        assert(nodes == 2 + 3*v.live);
        printf("%d records: %d live nodes, append: %d measure, %d reads\n", count-1, nodes, m.measured, m.reads);
        int y = milotic_heights_prefix(&v.heights, m.selected) + 5;
        milotic_scroll_to(ctx, id, y);
        m.reads = 0;
        assert(!milotic_virtual_refresh(&v, ctx, id, tpl, &provider, count, 0, width, HEIGHT, 0, 0, NULL));
        milotic_tick(ctx, width + 20, HEIGHT + 20, now++);
        assert(milotic_resolve_handle(ctx, handle) < 0);
        m.reads = m.measured = 0;
        ++count;
        assert(!milotic_virtual_refresh(&v, ctx, id, tpl, &provider, count, 0, width, HEIGHT, 0, 0, NULL));
        assert(m.measured == 1 && milotic_get_scroll_y(ctx, id) == y);
        m.base = 17;
        count -= m.base;
        m.fail = 1;
        assert(milotic_virtual_refresh(&v, ctx, id, tpl, &provider, count, m.base, width, HEIGHT, 0, 0, NULL) == MILOTIC_ERR_ROW_BINDING);
        m.fail = m.reads = m.measured = 0;
        assert(!milotic_virtual_refresh(&v, ctx, id, tpl, &provider, count, m.base, width, HEIGHT, 0, 0, NULL));
        assert(!m.measured && milotic_get_scroll_y(ctx, id) == milotic_heights_prefix(&v.heights, m.selected-m.base)+5);
        width = 100;
    }
    assert(m.sizes[1] > old_long);
    milotic_rect_t r;
    int item = milotic_find_row(ctx, id, m.selected, NULL, 0);
    assert(milotic_get_node_rect(ctx, item, &r) && r.y == 5 && r.h == m.sizes[1]);
    assert(milotic_get_checked(ctx, milotic_find_row(ctx, id, m.selected, "mark", 0)));
    assert(!milotic_get_checked(ctx, milotic_find_row(ctx, id, m.selected+1, "mark", 0)));
    uint32_t len;
    const char *text = milotic_get_text(ctx, milotic_find_row(ctx, id, m.selected, "line", 0), &len);
    assert(text && len == strlen(lines[1]) && !memcmp(text, lines[1], len));
    milotic_pointer_button(ctx, 30, 25, 1, 1);
    milotic_pointer_button(ctx, 30, 25, 1, 0);
    milotic_event_t ev;
    milotic_value_t key;
    assert(milotic_poll_event(ctx, &ev) && ev.kind == MILOTIC_EVENT_CLICK && !milotic_event_get(ctx, "item_key", 0, &key) && key.number == m.selected);
    m.reads = m.measured = 0;
    assert(!milotic_virtual_refresh(&v, ctx, id, tpl, &provider, count, 0, width, HEIGHT, 0, 0, NULL));
    assert(!m.reads && !m.measured);
    assert(!milotic_virtual_refresh(&v, ctx, id, tpl, &provider, 0, count, width, HEIGHT, 0, 0, NULL));
    assert(!v.live && !milotic_get_scroll_y(ctx, id));
    v.follow_tail = 0;
    m.sizes[0] = m.sizes[1] = 1200;
    if (count > 900000) {
        milotic_scroll_to(ctx, id, -1);
        assert(!milotic_virtual_refresh(&v, ctx, id, tpl, &provider, count, 0, width, HEIGHT, 0, 0, NULL));
        milotic_tick(ctx, width + 20, HEIGHT + 20, now++);
        assert(milotic_get_scroll_y(ctx, id) == 1200*count - HEIGHT);
        assert(milotic_find_row(ctx, id, m.base + count - 1, NULL, 0) >= 0);
    }
    free(bit); free(arena); free(scratch);
}

int main(int argc, char **argv) {
    assert(argc == 2);
    FILE *f = fopen(argv[1], "rb");
    assert(f && !fseek(f, 0, SEEK_END));
    long size = ftell(f);
    assert(size > 0);
    rewind(f);
    void *font = malloc(size);
    assert(font && fread(font, 1, size, f) == (size_t)size);
    fclose(f);
    run(1000, font, size);
    run(100000, font, size);
    run(1000000, font, size);
    free(font);
    return 0;
}

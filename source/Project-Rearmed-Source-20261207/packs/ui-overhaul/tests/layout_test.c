#include <assert.h>
#include <stdlib.h>
#include "layout.c"

static unsigned char *panel;
static uintptr_t expected_min, expected_max;
static unsigned writes, anchors, sizes, positions, scales, fail_at;
static unsigned stats_alpha_calls;
static float stats_alpha;
static unsigned preview_calls;
static unsigned thumb_calls;

static int read_data(uintptr_t at, void *out, size_t size)
{
    if (at < expected_min || at > expected_max || size > expected_max - at) return 1;
    memcpy(out, (const void *)at, size);
    return 0;
}

static int write_data(uintptr_t at, const void *value, size_t size)
{
    assert(at >= expected_min && at + size <= expected_max);
    if (++writes == fail_at) return 1;
    memcpy((void *)at, value, size);
    return 0;
}

static void set_size_stub(void *widget, uint64_t value)
{
    ++sizes;
    memcpy((unsigned char *)widget + 12, &value, sizeof value);
}

static void position_stub(void *widget, uint64_t value)
{
    ++positions;
    memcpy((unsigned char *)widget + 4, &value, sizeof value);
}

static void scale_stub(void *widget, uint64_t value)
{
    ++scales;
    memcpy((unsigned char *)widget + 28, &value, sizeof value);
}

static void alpha_stub(void *widget, float alpha)
{
    const uintptr_t at = (uintptr_t)widget;
    const uintptr_t base = (uintptr_t)panel;
    assert(at == base + stats_offset || at == base + list_offset + scrollbar_offset);
    if (at == base + stats_offset) {
        ++stats_alpha_calls;
        stats_alpha = alpha;
    }
}

static void extent_stub(void *widget, float value) { (void)widget; (void)value; }
static void update_stub(void *widget, float dt) { (void)widget; (void)dt; }

static void count_thumb(void *widget) { assert(widget); ++thumb_calls; }
static void count_anchor(void *node) { assert(node); ++anchors; }
static void quiet(HfMod *mod, const char *message, ...) { (void)mod; assert(message); }

static void set_u32(uintptr_t at, uint32_t value) { memcpy((void *)at, &value, sizeof value); }
static uint32_t get_u32(uintptr_t at) { uint32_t value; memcpy(&value, (void *)at, sizeof value); return value; }
static uint64_t get_pair(uintptr_t at) { uint64_t value; memcpy(&value, (void *)at, sizeof value); return value; }

static void fixture(uintptr_t list, uintptr_t preview)
{
    memset(panel, 0, expected_max - expected_min);
    writes = sizes = positions = scales = anchors = 0;
    set_size_stub((void *)list, pair(770, 785));
    set_size_stub((void *)(list + viewport_offset), pair(768, 785));
    set_size_stub((void *)preview, pair(1080, 1080));
    position_stub((void *)list, pair(200, -180));
    set_size_stub((void *)(expected_min + details_offset), pair(996, 170));
    position_stub((void *)(expected_min + details_offset), pair(0, 290));
    set_u32(list + list_flow_offset, flow_down);
    for (unsigned i = 0; i < 5; ++i)
        set_u32(list + group_offset + i * group_stride + group_flow_offset, flow_down);
    uintptr_t parent = list + list_flow_offset - 0x20;
    uintptr_t child = list + 0x3fe3e0;
    memcpy((void *)(parent + 0x10), &child, sizeof child);
    memcpy((void *)(child + 8), &parent, sizeof parent);
}

static void visible_stub(void *widget, uint8_t visible)
{
    uintptr_t at = (uintptr_t)widget;
    set_u32(at, (get_u32(at) & ~0x10u) | (visible ? 0x10u : 0u));
}

static void wrap_stub(void *widget, float width)
{
    memcpy((unsigned char *)widget + 0x28c, &width, sizeof width);
}

static void preview_stub(void *preview, uint32_t unit, float dt)
{
    assert(unit == 7 && dt == 0.25f);
    assert(get_pair((uintptr_t)preview + preview_modes_offset) == 0);
    ++preview_calls;
}

static uintptr_t projectile_row_stub(uint32_t type)
{
    if (type == 18 || type == 19) return expected_min;
    return 0;
}

static void *stock_projectile_stub(uint32_t type)
{
    return type == 20 ? (void *)expected_min : NULL;
}

int main(void)
{
    panel = calloc(1, 0x480000);
    assert(panel);
    expected_min = (uintptr_t)panel;
    expected_max = expected_min + 0x480000;
    const uintptr_t list = expected_min + list_offset;
    const uintptr_t preview = expected_min + preview_offset;
    HfApi mock = {.read = read_data, .write = write_data, .log = quiet};
    sdk = &mock;
    set_size = set_size_stub;
    next_position = position_stub;
    set_scale = scale_stub;
    anchor_child = count_anchor;

    fixture(list, preview);
    apply_layout(panel);
    assert(horizontal(list) && writes == 6 && anchors == 1 && scales == 2);
    assert(get_pair(list + 4) == pair(72, -788));
    assert(get_pair(list + content_offset + 28) == pair(card_scale, card_scale));
    assert(get_pair(preview + 4) == pair(-404, 238));
    assert(get_pair(preview + 28) == pair(preview_scale, preview_scale));
    assert(get_pair(expected_min + details_offset + 4) == pair(-780, 544));

    fixture(list, preview);
    fail_at = 4;
    apply_layout(panel);
    assert(!horizontal(list) && anchors == 0 && scales == 0);
    assert(get_pair(expected_min + details_offset + 4) == pair(0, 290));
    assert(get_u32(list + list_flow_offset) == flow_down);
    for (unsigned i = 0; i < 5; ++i)
        assert(get_u32(list + group_offset + i * group_stride + group_flow_offset) == flow_down);

    fail_at = 0;
    fixture(list, preview);
    stats_button_id = 1;
    set_alpha = alpha_stub;
    next_update = update_stub;
    scroll_extent = extent_stub;
    const uintptr_t config = expected_min + 0x3fe788 + 0x24e0;
    position_stub((void *)config, pair(91, 19));
    apply_layout(panel);
    assert(stats_alpha_calls == 1 && stats_alpha == 0);
    assert(get_pair(config + 4) == pair(91, 19));
    atomic_store(&stats_requested, 1);
    update_list((void *)list, 0);
    assert(stats_alpha_calls == 2 && stats_alpha == 1);
    atomic_store(&stats_requested, 0);
    update_list((void *)list, 0);
    assert(stats_alpha_calls == 3 && stats_alpha == 0);
    assert(get_pair(config + 4) == pair(91, 19));

    fixture(list, preview);
    position_stub((void *)(expected_min + details_offset), pair(5, 290));
    place_details(panel);
    assert(get_pair(expected_min + details_offset + 4) == pair(5, 290));
    const uintptr_t optics = group_at(list, 1);
    const uintptr_t muzzle = group_at(list, 3);
    const uintptr_t scrollbar = list + scrollbar_offset;
    set_u32(optics, 0x10);
    set_u32(optics + 0xcc4d4, 3);
    set_u32(muzzle, 0x10);
    set_u32(muzzle + 0xcc4d4, 2);
    assert(available_slots(list) == ((1u << 1) | (1u << 3)));
    const uintptr_t optic_row = optics + 0x3c8;
    const uintptr_t muzzle_row = muzzle + 0x3c8;
    set_u32(optic_row, 0x10);
    set_u32(muzzle_row, 0x10);
    set_u32(optics + 0x110, 0x10);
    set_visible = visible_stub;
    filter_slots(list, available_slots(list), 4);
    assert(get_u32(optics) == 0 && get_u32(muzzle) == 0x10);
    assert(get_u32(optic_row) == 0 && get_u32(muzzle_row) == 0x10);
    assert(available_slots(list) == ((1u << 1) | (1u << 3)));
    filter_slots(list, available_slots(list), choose_slot(available_slots(list), 0, 0));
    assert(get_u32(optics) == 0x10 && get_u32(muzzle) == 0);
    assert(get_u32(optic_row) == 0x10 && get_u32(muzzle_row) == 0);
    assert(choose_slot(available_slots(list), 4, 2) == 4);
    assert(get_u32(optics + 0x110) == 0);
    refresh_scroll_thumb = count_thumb;
    set_u32(scrollbar + 0x7b8, 0x3f000000);
    set_scroll(list, 0.5f, 300.0f);
    assert(get_pair(list + content_offset + 4) == pair(-150, 0));
    set_scroll(list, 0, 0);
    assert(get_pair(list + content_offset + 4) == pair(0, 0));
    assert(get_u32(scrollbar + 0x7b8) == 0 && thumb_calls == 2);

    const uintptr_t row = optics + 0x3c8;
    const uintptr_t name = row + 0x1e28;
    set_size_stub((void *)row, pair(584, 60));
    set_size_stub((void *)(row + 0x110), pair(584, 60));
    set_size_stub((void *)(row + 0xaa8), pair(572, 48));
    position_stub((void *)name, pair(70, 22));
    wrap_stub((void *)name, 490.0f);
    const uintptr_t node = optics + 0xca4c8;
    memcpy((void *)node, &row, sizeof row);
    set_anchor = scale_stub;
    set_pivot = scale_stub;
    set_wrap_width = wrap_stub;
    resize_cards(list);
    assert(get_pair(row + 12) == pair(card_width, card_height));
    assert(get_pair(row + 0x110 + 12) == pair(card_width, card_height));
    assert(get_pair(name + 4) == pair(70, 0));
    float gap = 0;
    memcpy(&gap, (const void *)(node + 0x34), sizeof gap);
    assert(gap == card_gap);
    set_size_stub((void *)row, pair(584, 60));
    set_size_stub((void *)(row + 0x110), pair(584, 60));
    set_size_stub((void *)(row + 0xaa8), pair(572, 48));
    position_stub((void *)name, pair(70, 22));
    set_u32(name, 8u << 18);
    resize_cards(list);
    assert(get_pair(name + 12) == pair(card_width - 105, 0));
    assert(get_pair(name + 4) == pair(70, 0));

    position_stub((void *)config, pair(0, 320));
    move_config(panel);
    assert(get_pair(config + 4) == pair(-540, -198));
    assert(get_pair(config + 28) == pair(0.44f, 0.44f));

    set_u32(optics + 0xcc4d4, 5);
    assert(attachment_scroll_extent(list, 2) == 0);
    set_u32(optics + 0xcc4d4, 7);
    const float extent = attachment_scroll_extent(list, 2);
    assert(extent > 423.99f && extent < 424.01f);
    assert(attachment_scroll_extent(list, 0) == 0);

    const uintptr_t footer = expected_min + footer_offset;
    set_size_stub((void *)footer, pair(656, 60));
    set_size_stub((void *)(footer + footer_image_offset), pair(656, 60));
    position_stub((void *)footer, pair(0, 4));
    extend_footer(footer);
    assert(get_pair(footer + 12) == pair(1448, 60));
    assert(get_pair(footer + footer_clip_offset + 12) == pair(1448, 60));
    assert(get_pair(footer + footer_image_offset + 12) == pair(1448, 60));
    assert(get_pair(footer + 4) == pair(-792, 4));
    assert(get_pair(footer + footer_message_offset + 4) == pair(792, 0));

    const uintptr_t modes = preview + preview_modes_offset;
    set_u32(modes, 2);
    set_u32(modes + 4, 4);
    next_preview = preview_stub;
    run_fixed_preview((void *)preview, 7, 0.25f);
    assert(preview_calls == 1 && get_u32(modes) == 2 && get_u32(modes + 4) == 4);
    set_u32(modes, 0);
    set_u32(modes + 4, 0);
    run_fixed_preview((void *)preview, 7, 0.25f);
    assert(preview_calls == 2 && get_pair(modes) == 0);

    fixture(list, preview);
    const uintptr_t pattern_preview = expected_min + pattern_preview_offset;
    const uintptr_t pattern_details = expected_min + pattern_details_offset;
    position_stub((void *)list, pair(197, -179));
    set_size_stub((void *)pattern_preview, pair(1080, 1080));
    position_stub((void *)pattern_details, pair(0, -25));
    apply_pattern_layout(panel);
    assert(horizontal(list) && pattern_list == list);
    assert(get_pair(pattern_preview + 4) == pair(-404, 238));
    assert(get_pair(pattern_details + 4) == pair(-780, 544));

    mock.projectile_row = projectile_row_stub;
    set_u32(expected_min, 19);
    HfProjectileSettings projectile;
    Ballistics ammo = {.primary = UINT32_MAX, .magazine = 18, .projectile = 19};
    assert(resolve_primary(&ammo, &projectile) == 19);
    ammo.projectile = 0;
    assert(resolve_primary(&ammo, &projectile) == 0);

    native_stock_projectile = stock_projectile_stub;
    ammo.secondary_candidate = 20;
    set_u32(expected_min, 20);
    assert(resolve_primary(&ammo, &projectile) == 20);

    free(panel);
    return 0;
}
















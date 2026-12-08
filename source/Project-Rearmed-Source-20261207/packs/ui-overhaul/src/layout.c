#include "hellforge_mod.h"
#include <string.h>
#include <math.h>
#include <stdio.h>
#include <stdatomic.h>
#include <windows.h>

typedef void (*BuildPanel)(void *panel);
typedef void (*SetPair)(void *widget, uint64_t pair);
typedef void (*SetScalar)(void *widget, float value);
typedef void (*SetVisible)(void *widget, uint8_t visible);
typedef void (*UpdateList)(void *list, float dt);
typedef void (*UpdatePreview)(void *preview, uint32_t unit, float dt);

enum {
    build_panel_rva = 0x19fec30,
    build_panel_return_rva = 0x19fdbce,
    set_size_rva = 0x1447160,
    set_position_rva = 0x14476a0,
    build_pattern_rva = 0x1a00550,
    build_pattern_return_rva = 0x19fdbf4,
    pattern_preview_offset = 0x3fe788 + 0xb130,
    pattern_details_offset = 0x3fe788 + 0x9828,
    pattern_footer_offset = 0x3fe788 + 0x49f0,
    list_offset = 0x110,
    viewport_offset = 0x110,
    content_offset = 0x220,
    list_flow_offset = 0x3fe380,
    group_offset = 0x330,
    group_stride = 0xcc4e0,
    group_flow_offset = 0xca3e8,
    scrollbar_offset = 0x3fdb90,
    preview_offset = 0x3fe788 + 0x220,
    details_offset = 0x3fe788 + 0xbd8,
    stats_offset = 0x3fe788 + 0xfac8,
    footer_offset = 0x3fe788 + 0x65730,
    footer_clip_offset = 0x110,
    footer_image_offset = 0x220,
    footer_message_offset = 0x378,
    config_offset = 0x3fe788 + 0x24e0,
    preview_modes_offset = 0x7d8,
    preview_update_rva = 0x18ea830,
    preview_release_rva = 0x18e8470,
    update_rva = 0x1a044a0,
    scroll_fraction_rva = 0x1793f60,
    scroll_extent_rva = 0x1794600,
    scroll_thumb_rva = 0x1794570,
    set_visible_rva = 0x14508e0,
    wrap_width_rva = 0x143c400,
    plain_init_rva = 0x143afa0,
    multiline_init_rva = 0x14401a0,
    plain_text_rva = 0x143bf90,
    multiline_text_rva = 0x1441720,
    plain_pulse_rva = 0x143d160,
    set_anchor_rva = 0x144f160,
    set_pivot_rva = 0x144f0d0,
    alpha_rva = 0x1448ad0,
    scale_rva = 0x1447ed0,
    anchor_rva = 0x18f59c0,
    flow_down = 2,
    flow_right = 4,
};

static const HfApi *sdk;
static HfMod *owner;
static uintptr_t game;
static BuildPanel next_panel;
static SetPair set_size, next_position, set_scale;
static SetScalar scroll_extent, scroll_fraction, set_alpha, set_wrap_width;
static SetVisible set_visible;
typedef void (*SetTextId)(void *widget, uint32_t id);
static SetTextId next_text_id, multiline_text_id;
static BuildPanel next_label_init, multiline_init, next_label_pulse;
static SetPair set_anchor, set_pivot;
static SetScalar next_wrap_width;
static _Thread_local int building_attachment_labels;
static UpdateList next_update;
static UpdatePreview next_preview;
static BuildPanel next_preview_release;
static void *fixed_preview, *fixed_pattern_preview;
static uintptr_t pattern_list;
static BuildPanel next_pattern_panel;
static atomic_bool drawing_pattern;
static BuildPanel anchor_child, refresh_scroll_thumb;
static int noted;
static atomic_ullong last_customize_frame;
typedef uint8_t (*BuildRecord)(const void *, uint64_t, void *);
typedef void (*BuildRecoil)(void *, uint32_t, const void *);
typedef void (*ResolveParts)(void *, const void *, uint32_t, void *, void *, void *, void *, void *, void *);

enum {
    preview_horizontal_recoil, preview_vertical_recoil, preview_sway, preview_ergonomics,
    preview_capacity, preview_magazines, preview_reload, preview_stat_count
};

typedef struct {
    float values[preview_stat_count];
    unsigned available;
} PreviewStats;

typedef struct {
    PreviewStats preview;
    uint64_t resource;
    float spread[2], recoil_climb[2], sway, ergonomics, rpm;
    uint32_t capacity, spare_magazines;
    int has_magazine;
    uint32_t projectile, secondary_candidate, magazine, primary, alternate;
    uint32_t direct_damage;
    int has_spread, uses_base, spray, beam;
} Ballistics;

static BuildRecord native_weapon_data, native_projectile, native_magazine, native_rounds;
typedef void *(*TypeRecord)(uint64_t type);
typedef void *(*TableRecord)(uint32_t id);
static TypeRecord native_stock_projectile_weapon, native_stock_magazine, native_stock_rounds;
static TableRecord native_stock_projectile, native_stock_damage;
static uint32_t last_unresolved_weapon;
static BuildRecoil native_recoil;
static ResolveParts native_resolve_parts;
static _Thread_local uint64_t stats_weapon_resource;
static _Thread_local PreviewStats pending_preview_stats;
static _Thread_local Ballistics *capturing_ballistics;
static SRWLOCK ballistics_lock = SRWLOCK_INIT;
static Ballistics current_ballistics;
static int ballistics_ready;

static void publish_ballistics(Ballistics snapshot)
{
    AcquireSRWLockExclusive(&ballistics_lock);
    current_ballistics = snapshot;
    ReleaseSRWLockExclusive(&ballistics_lock);
}

static void copy_handling(Ballistics *snapshot, const HfWeaponData *data)
{
    snapshot->spread[0] = data->horizontal_spread;
    snapshot->spread[1] = data->vertical_spread;
    snapshot->recoil_climb[0] = data->recoil_climb_horizontal;
    snapshot->recoil_climb[1] = data->recoil_climb_vertical;
    snapshot->sway = data->sway;
    snapshot->ergonomics = data->ergonomics;
    snapshot->has_spread = 1;
}

static void copy_magazine(Ballistics *snapshot, const HfWeaponMagazine *magazine)
{
    snapshot->magazine = magazine->magazine_type == 1 && magazine->pattern[0] ?
                         magazine->pattern[0] : magazine->first_projectile;
    snapshot->capacity = magazine->capacity;
    snapshot->spare_magazines = magazine->starting_magazines;
    snapshot->has_magazine = 1;
}

static uint8_t capture_weapon_data(const void *config, uint64_t weapon, void *out)
{
    const uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    const uint8_t ok = native_weapon_data(config, weapon, out);
    if (ok && capturing_ballistics && caller == game + 0x75b386) {
        capturing_ballistics->resource = weapon;
        HfWeaponData data;
        if (sdk->read((uintptr_t)out, &data, sizeof data) == 0)
            copy_handling(capturing_ballistics, &data);
    }
    return ok;
}

static uint8_t capture_projectile(const void *config, uint64_t weapon, void *out)
{
    const uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    const uint8_t ok = native_projectile(config, weapon, out);
    if (ok && capturing_ballistics &&
        (caller == game + 0x75b85a || caller == game + 0x75b578)) {
        HfProjectileWeapon record;
        if (sdk->read((uintptr_t)out, &record, sizeof record) == 0) {
            if (caller == game + 0x75b85a) capturing_ballistics->projectile = record.projectile;
            else capturing_ballistics->secondary_candidate = record.projectile;
            if (record.fire_rate[1] > 0) capturing_ballistics->rpm = record.fire_rate[1];
        }
    }
    return ok;
}

static uint8_t capture_magazine(const void *config, uint64_t weapon, void *out)
{
    const uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    const uint8_t ok = native_magazine(config, weapon, out);
    if (ok && capturing_ballistics && caller == game + 0x75b665) {
        HfWeaponMagazine magazine;
        if (sdk->read((uintptr_t)out, &magazine, sizeof magazine) == 0)
            copy_magazine(capturing_ballistics, &magazine);
    }
    return ok;
}

static uint8_t capture_rounds(const void *config, uint64_t weapon, void *out)
{
    const uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    const uint8_t ok = native_rounds(config, weapon, out);
    if (ok && capturing_ballistics && caller == game + 0x75b640) {
        HfWeaponRounds rounds;
        if (sdk->read((uintptr_t)out, &rounds, sizeof rounds) == 0) {
            capturing_ballistics->primary = rounds.primary_projectile;
            capturing_ballistics->alternate = rounds.alternate_projectile;
        }
    }
    return ok;
}

static void capture_parts(void *context, const void *weapon, uint32_t player, void *selection,
                          void *arg5, void *arg6, void *arg7, void *arg8, void *arg9)
{
    const int customize_stats = (uintptr_t)__builtin_return_address(0) == game + 0x1a0bd27;
    if (!customize_stats) {
        native_resolve_parts(context, weapon, player, selection, arg5, arg6, arg7, arg8, arg9);
        return;
    }

    stats_weapon_resource = 0;
    if (weapon) sdk->read((uintptr_t)weapon + 8, &stats_weapon_resource, sizeof stats_weapon_resource);
    native_resolve_parts(context, weapon, player, selection, arg5, arg6, arg7, arg8, arg9);

    /* The native card renders this first output array for the previewed configuration. */
    static const uint32_t ids[] = {8, 7, 4, 28, 16, 12, 10};
    uint32_t resolved[preview_stat_count];
    pending_preview_stats = (PreviewStats){0};
    if (sdk->read((uintptr_t)selection, resolved, sizeof resolved) != 0 ||
        sdk->read((uintptr_t)arg6, pending_preview_stats.values, sizeof pending_preview_stats.values) != 0)
        return;
    for (unsigned i = 0; i < preview_stat_count; ++i)
        if (resolved[i] == ids[i] && isfinite(pending_preview_stats.values[i]) && pending_preview_stats.values[i] >= 0)
            pending_preview_stats.available |= 1u << i;
}

static int read_weapon_record(uint64_t resource, const char *component, void *out, size_t size)
{
    if (!resource || !sdk->component_record) return 0;
    uint32_t stride = 0;
    const uintptr_t record = sdk->component_record(component, resource, &stride);
    return record && stride >= size && sdk->read(record, out, size) == 0;
}

static int read_ammo_record(uint64_t resource, const char *component, TypeRecord native,
                            void *out, size_t size)
{
    if (read_weapon_record(resource, component, out, size)) return 1;
    const uintptr_t record = resource && native ? (uintptr_t)native(resource) : 0;
    return record && sdk->read(record, out, size) == 0;
}

static int read_projectile(uint32_t type, HfProjectileSettings *flight)
{
    if (!type || type == UINT32_MAX) return 0;
    const uintptr_t row = sdk->projectile_row(type);
    if (row && sdk->read(row, flight, sizeof *flight) == 0 && flight->type == type) return 1;
    /* The native vanilla lookup is directly indexed and expects an in-range ID. */
    const uintptr_t stock = native_stock_projectile && type < 351 ?
                            (uintptr_t)native_stock_projectile(type) : 0;
    return stock && sdk->read(stock, flight, sizeof *flight) == 0 && flight->type == type;
}

static uint32_t resolve_primary(const Ballistics *snapshot, HfProjectileSettings *flight)
{
    const uint32_t candidates[] = {snapshot->primary, snapshot->magazine, snapshot->projectile,
                                   snapshot->secondary_candidate};
    for (size_t i = 0; i < sizeof candidates / sizeof candidates[0]; ++i)
        if (read_projectile(candidates[i], flight)) return candidates[i];
    return 0;
}

static void fill_base_ballistics(Ballistics *snapshot, uint64_t resource)
{
    HfWeaponData data;
    if (!snapshot->has_spread && read_weapon_record(resource, "WeaponDataComponentData", &data, sizeof data)) {
        copy_handling(snapshot, &data);
        snapshot->uses_base = 1;
    }
    HfProjectileSettings flight;
    const uint32_t preview_projectile = resolve_primary(snapshot, &flight);
    HfWeaponMagazine magazine;
    if (!snapshot->has_magazine && !snapshot->primary &&
        read_ammo_record(resource, "WeaponMagazineComponentData", native_stock_magazine, &magazine, sizeof magazine)) {
        Ballistics base_magazine = {0};
        copy_magazine(&base_magazine, &magazine);
        snapshot->capacity = base_magazine.capacity;
        snapshot->spare_magazines = base_magazine.spare_magazines;
        snapshot->has_magazine = 1;
        if (!preview_projectile) snapshot->magazine = base_magazine.magazine;
        snapshot->uses_base = 1;
    }
    HfProjectileWeapon projectile;
    const int has_projectile = read_ammo_record(resource, "ProjectileWeaponComponentData",
                                               native_stock_projectile_weapon, &projectile, sizeof projectile);
    if (!(snapshot->rpm > 0) && has_projectile && projectile.fire_rate[1] > 0) {
        snapshot->rpm = projectile.fire_rate[1];
        snapshot->uses_base = 1;
    }
    if (preview_projectile) return;

    HfWeaponRounds rounds;
    if (read_ammo_record(resource, "WeaponRoundsComponentData", native_stock_rounds, &rounds, sizeof rounds)) {
        if (read_projectile(rounds.primary_projectile, &flight)) snapshot->primary = rounds.primary_projectile;
        if (read_projectile(rounds.alternate_projectile, &flight)) snapshot->alternate = rounds.alternate_projectile;
    }
    if (has_projectile && read_projectile(projectile.projectile, &flight))
        snapshot->projectile = projectile.projectile;
    if (resolve_primary(snapshot, &flight)) {
        snapshot->uses_base = 1;
        return;
    }

    HfSprayWeapon spray;
    if (read_weapon_record(resource, "SprayWeaponComponentData", &spray, sizeof spray)) {
        if (read_projectile(spray.projectile, &flight)) snapshot->projectile = spray.projectile;
        snapshot->direct_damage = spray.damage;
        snapshot->spray = !resolve_primary(snapshot, &flight) && spray.damage;
        if (snapshot->spray || resolve_primary(snapshot, &flight)) {
            snapshot->uses_base = 1;
            return;
        }
    }

    uint32_t beam_type = UINT32_MAX;
    if (sdk->size >= offsetof(HfApi, beam_row) + sizeof sdk->beam_row && sdk->beam_row &&
        read_weapon_record(resource, "BeamWeaponComponentData", &beam_type, sizeof beam_type) &&
        beam_type != UINT32_MAX) {
        HfBeamSettings beam;
        const uintptr_t row = sdk->beam_row(beam_type);
        if (row && sdk->read(row, &beam, sizeof beam) == 0 && beam.damage) {
            snapshot->direct_damage = beam.damage;
            snapshot->beam = 1;
            snapshot->uses_base = 1;
        }
    }
}

static void capture_recoil(void *widget, uint32_t weapon, const void *config)
{
    const uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    if (caller != game + 0x1a0608a || (fixed_preview &&
        (uintptr_t)widget != (uintptr_t)fixed_preview + 0x1ad40 - 0x220)) {
        native_recoil(widget, weapon, config);
        return;
    }
    uint64_t resource = stats_weapon_resource;
    stats_weapon_resource = 0;
    if (!resource && sdk->weapon_entity) resource = sdk->weapon_entity(weapon);
    Ballistics snapshot = {.preview = pending_preview_stats};
    pending_preview_stats = (PreviewStats){0};
    Ballistics *previous = capturing_ballistics;
    capturing_ballistics = &snapshot;
    native_recoil(widget, weapon, config);
    capturing_ballistics = previous;
    if (!resource) resource = snapshot.resource;
    fill_base_ballistics(&snapshot, resource);
    HfProjectileSettings flight;
    if (weapon && !snapshot.direct_damage && !resolve_primary(&snapshot, &flight) &&
        weapon != last_unresolved_weapon) {
        last_unresolved_weapon = weapon;
        sdk->log(owner, "Customize ammo unresolved: weapon=%u resource=%llx rounds=%u magazine=%u projectile=%u other=%u",
                 weapon, (unsigned long long)resource, snapshot.primary, snapshot.magazine,
                 snapshot.projectile, snapshot.secondary_candidate);
    }
    publish_ballistics(snapshot);
}

static atomic_bool stats_requested;
static atomic_bool stats_frame_open;
static atomic_uint visible_slots;
static atomic_uint pending_slot;
static atomic_uint selected_slot;
static atomic_uint scroll_thumb_units;
static atomic_uint scroll_position_units;
static atomic_uint pending_scroll_units;
enum { scroll_units = 10000 };
static const char *const slot_labels[] = {"Pattern", "Optics", "Underbarrel", "Muzzle", "Magazine"};
enum { slot_count = sizeof slot_labels / sizeof slot_labels[0] };
static int stats_button_id;

static uint64_t pair(float x, float y)
{
    const float coordinates[2] = {x, y};
    uint64_t result;
    memcpy(&result, coordinates, sizeof result);
    return result;
}

static int stock_geometry(uintptr_t list, uintptr_t viewport)
{
    uint64_t list_position, list_size, viewport_size;
    return sdk->read(list + 4, &list_position, sizeof list_position) == 0 &&
           sdk->read(list + 12, &list_size, sizeof list_size) == 0 &&
           sdk->read(viewport + 12, &viewport_size, sizeof viewport_size) == 0 &&
           (list_position == pair(200.0f, -180.0f) || list_position == pair(197.0f, -179.0f)) &&
           list_size == pair(770.0f, 785.0f) &&
           viewport_size == pair(768.0f, 785.0f);
}

static const float strip_width = 1424.0f;
static const float strip_height = 118.0f;
static const float card_scale = 0.66f;
static const float card_height = 86.0f;
static const float card_width = 382.0f;
static const float card_gap = 18.0f;
static const float preview_scale = 0.96f * 1.30f;

static int is_foreground(void)
{
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId();
}

static void draw_gameplay_stats(const HfDraw *d, const HfInput *input, int clicked)
{
    const float right = (d->width + 1920.0f) * 0.5f - 56.0f;
    const float left = right - 330.0f;
    const float top = d->height - 827.0f;
    const HfColour yellow = HF_RGBA(255, 233, 0, 255);
    const HfColour border = HF_RGBA(98, 99, 98, 255);
    const HfColour body = HF_RGBA(12, 13, 14, 248);

    AcquireSRWLockShared(&ballistics_lock);
    const Ballistics snapshot = current_ballistics;
    ReleaseSRWLockShared(&ballistics_lock);

    HfProjectileSettings flight;
    const uint32_t primary = resolve_primary(&snapshot, &flight);
    HfProjectileSettings alternate_flight;
    const int has_alternate = snapshot.alternate != primary &&
                              read_projectile(snapshot.alternate, &alternate_flight);
    static int alternate;
    if (!has_alternate) alternate = 0;
    if (alternate) flight = alternate_flight;
    const int flight_ok = alternate || primary != 0;
    HfDamageInfo damage;
    const uint32_t damage_id = flight_ok && flight.damage ? flight.damage : snapshot.direct_damage;
    const uintptr_t damage_row = damage_id ? sdk->damage_row(damage_id) : 0;
    int damage_ok = damage_row && sdk->read(damage_row, &damage, sizeof damage) == 0 &&
                    damage.id == damage_id;
    if (!damage_ok && damage_id && damage_id < 650 && native_stock_damage) {
        const uintptr_t stock = (uintptr_t)native_stock_damage(damage_id);
        damage_ok = stock && sdk->read(stock, &damage, sizeof damage) == 0 && damage.id == damage_id;
    }
    const char *labels[] = {
        "Horizontal spread", "Vertical spread", "Projectile speed", "Drag coefficient",
        "Durable damage", "Standard damage", "Armor penetration (direct)",
        "Horizontal recoil", "Vertical recoil", "Sway", "Ergonomics",
        "Default fire rate", "Capacity", "Spare magazines", "Reload time"
    };
    char values[sizeof labels / sizeof labels[0]][32];
    for (size_t i = 0; i < sizeof labels / sizeof labels[0]; ++i) strcpy(values[i], "Unavailable");
    for (unsigned i = 0; i < 2; ++i)
        if (snapshot.has_spread && isfinite(snapshot.spread[i]) && snapshot.spread[i] >= 0)
            snprintf(values[i], sizeof values[i], "%.2f mrad", snapshot.spread[i]);
    if (flight_ok && isfinite(flight.velocity) && flight.velocity > 0)
        snprintf(values[2], sizeof values[2], "%.1f m/s", flight.velocity);
    if (flight_ok && isfinite(flight.drag) && flight.drag >= 0)
        snprintf(values[3], sizeof values[3], "%.4g", flight.drag);
    if (!flight_ok && (snapshot.spray || snapshot.beam)) {
        const char *reason = snapshot.beam ? "N/A (beam)" : "N/A (spray)";
        strcpy(values[2], reason);
        strcpy(values[3], reason);
    }
    if (damage_ok) {
        snprintf(values[4], sizeof values[4], "%d", damage.durable_damage);
        snprintf(values[5], sizeof values[5], "%d", damage.standard_damage);
        snprintf(values[6], sizeof values[6], "%u", damage.armor_penetration[0]);
    }
    if (snapshot.has_spread) {
        const float handling[] = {snapshot.recoil_climb[0], snapshot.recoil_climb[1],
                                  snapshot.sway, snapshot.ergonomics};
        for (unsigned i = 0; i < 4; ++i)
            if (isfinite(handling[i])) snprintf(values[i + 7], sizeof values[i + 7], "%.2f", handling[i]);
    }
    if (isfinite(snapshot.rpm) && snapshot.rpm > 0)
        snprintf(values[11], sizeof values[11], "%.0f RPM", snapshot.rpm);
    if (snapshot.has_magazine) {
        snprintf(values[12], sizeof values[12], "%u", snapshot.capacity);
        snprintf(values[13], sizeof values[13], "%u", snapshot.spare_magazines);
    }

    static const unsigned panel_rows[] = {7, 8, 9, 10, 12, 13, 14};
    static const char *const formats[] = {"%.0f", "%.0f", "%.2f", "%.0f", "%.0f", "%.0f", "%.2f s"};
    for (unsigned i = 0; i < preview_stat_count; ++i) {
        if (snapshot.preview.available & (1u << i)) {
            const unsigned row_index = panel_rows[i];
            snprintf(values[row_index], sizeof values[row_index], formats[i], snapshot.preview.values[i]);
        }
    }
    if (snapshot.has_spread && !(snapshot.preview.available & (1u << preview_horizontal_recoil)))
        labels[7] = "Horizontal recoil climb";
    if (snapshot.has_spread && !(snapshot.preview.available & (1u << preview_vertical_recoil)))
        labels[8] = "Vertical recoil climb";

    const float footer_y = top + 320;
    d->rect(left, top, right, footer_y + 14, body, border, 1);
    d->text(left + 12, top + 16, "STATS", 16, HF_FACE_TITLE, HF_ALIGN_LEFT, yellow);
    for (size_t i = 0; i < sizeof labels / sizeof labels[0]; ++i) {
        const float y = top + 38 + (float)i * 18;
        d->text(left + 12, y, labels[i], 15, HF_FACE_TITLE, HF_ALIGN_LEFT, HF_RGBA(224, 224, 224, 255));
        d->text(right - 12, y, values[i], 15, HF_FACE_TITLE, HF_ALIGN_RIGHT, yellow);
    }
    if (snapshot.uses_base)
        d->text(left + 12, footer_y, "Includes base values", 13, HF_FACE_TITLE, HF_ALIGN_LEFT, yellow);
    if (has_alternate) {
        const int ammo_hover = input->x >= left + 165 && input->x < right &&
                               input->y >= footer_y - 11 && input->y < footer_y + 12;
        d->text(right - 12, footer_y, alternate ? "ALTERNATE AMMO" : "PRIMARY AMMO",
                14, HF_FACE_TITLE, HF_ALIGN_RIGHT, yellow);
        if (clicked && ammo_hover) alternate = !alternate;
    }
}

static int draw_controls(void *user, const HfDraw *d, const HfInput *input, float dt)
{
    (void)user;
    (void)dt;
    if (input->closing) return 0;
    const int down = is_foreground() && (GetAsyncKeyState(VK_LBUTTON) & 0x8000);
    static int was_down;
    const int clicked = down && !was_down;
    was_down = down;
    const unsigned long long last = atomic_load(&last_customize_frame);
    if (!last || GetTickCount64() - last > 180) return 1;
    const int pattern = atomic_load(&drawing_pattern);
    const HfColour yellow = HF_RGBA(255, 233, 0, 255);
    if (!pattern) {
        const float right = (d->width + 1920.0f) * 0.5f - 450.0f;
        const float left = right - 136.0f;
        const float top = d->height - 155.0f;
        const float bottom = top + 38.0f;
        const int hover = input->x >= left && input->x < right &&
                          input->y >= top && input->y < bottom;
        if (hover && clicked) atomic_store(&stats_requested, !atomic_load(&stats_requested));
        const int expanded = atomic_load(&stats_frame_open);
        d->rect(left, top, right, bottom, HF_RGBA(12, 13, 14, 248),
                hover || expanded ? yellow : HF_RGBA(98, 99, 98, 255), 1.5f);
        d->text((left + right) * 0.5f, (top + bottom) * 0.5f,
                expanded ? "HIDE STATS" : "SHOW STATS", 17.0f, HF_FACE_TITLE,
                HF_ALIGN_CENTRE, yellow);
        if (expanded && ballistics_ready) draw_gameplay_stats(d, input, clicked);
    }
    const unsigned slots = pattern ? 0 : atomic_load(&visible_slots);
    const float origin = (d->width - 1920.0f) * 0.5f;
    const float category_top = d->height - 341.0f;
    const float category_bottom = category_top + 38.0f;
    float category_left = origin + 72.0f + card_gap * card_scale;
    const unsigned selected = atomic_load(&selected_slot);
    for (unsigned i = 0; i < slot_count; ++i) {
        if (!(slots & (1u << i))) continue;
        const float category_right = category_left + 147.0f;
        const int inside = input->x >= category_left && input->x < category_right &&
                           input->y >= category_top && input->y < category_bottom;
        if (inside && clicked) atomic_store(&pending_slot, i + 1);
        d->rect(category_left, category_top, category_right, category_bottom,
                HF_RGBA(12, 13, 14, 248), inside || selected == i + 1 ? yellow : HF_RGBA(98, 99, 98, 255), 1.5f);
        d->text((category_left + category_right) * 0.5f, (category_top + category_bottom) * 0.5f,
                slot_labels[i], 18.0f, HF_FACE_TITLE, HF_ALIGN_CENTRE, yellow);
        category_left = category_right + 8.0f;
    }
    const unsigned thumb_units = atomic_load(&scroll_thumb_units);
    const unsigned position_units = atomic_load(&scroll_position_units);
    static int dragging;
    if (!down || !thumb_units) dragging = 0;
    if (thumb_units && thumb_units < scroll_units) {
        const float track_left = origin + 72.0f;
        const float track_width = strip_width - 16.0f;
        const float track_top = d->height - 181.0f;
        const float track_bottom = track_top + 9.0f;
        const float thumb_width = track_width * thumb_units / scroll_units;
        const float travel = track_width - thumb_width;
        const float thumb_left = track_left + travel * position_units / scroll_units;
        if (clicked && input->x >= track_left && input->x < track_left + track_width &&
            input->y >= track_top - 7.0f && input->y < track_bottom + 7.0f)
            dragging = 1;
        if (dragging) {
            float fraction = (input->x - track_left - thumb_width * 0.5f) / travel;
            if (fraction < 0) fraction = 0;
            if (fraction > 1) fraction = 1;
            atomic_store(&pending_scroll_units, 1u + (unsigned)(fraction * scroll_units));
        }
        d->rect(track_left, track_top, track_left + track_width, track_bottom,
                HF_RGBA(10, 11, 12, 240), HF_RGBA(83, 84, 85, 255), 1.0f);
        d->rect(thumb_left, track_top + 1.0f, thumb_left + thumb_width,
                track_bottom - 1.0f, yellow, yellow, 0.0f);
    }
    return 1;
}

static int horizontal(uintptr_t list)
{
    uint32_t flow = 0;
    uint64_t size = 0;
    return sdk->read(list + list_flow_offset, &flow, sizeof flow) == 0 && flow == flow_right &&
           sdk->read(list + 12, &size, sizeof size) == 0 && size == pair(strip_width, strip_height);
}

static void move_widget(void *widget, uint64_t packed)
{
    const uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    if ((caller == game + 0x1a045a8 || caller == game + 0x1a046bb) &&
        horizontal((uintptr_t)widget - content_offset)) {
        float position[2];
        memcpy(position, &packed, sizeof position);
        packed = pair(-position[1], 0.0f);
    }
    next_position(widget, packed);
}

static uintptr_t group_at(uintptr_t list, unsigned index)
{
    return list + group_offset + index * group_stride;
}

static unsigned available_slots(uintptr_t list)
{
    unsigned result = 0;
    for (unsigned i = 0; i < slot_count; ++i) {
        uint32_t rows = 0;
        if (sdk->read(group_at(list, i) + 0xcc4d4, &rows, sizeof rows) == 0 &&
            rows > 0 && rows <= 64) result |= 1u << i;
    }
    return result;
}

static void show_widget(uintptr_t widget, int show)
{
    uint32_t flags = 0;
    if (sdk->read(widget, &flags, sizeof flags) == 0 &&
        ((flags & 0x10u) != 0) != show) set_visible((void *)widget, (uint8_t)show);
}

static unsigned choose_slot(unsigned available, unsigned requested, unsigned current)
{
    if (requested >= 1 && requested <= slot_count && (available & (1u << (requested - 1))))
        return requested;
    if (current >= 1 && current <= slot_count && (available & (1u << (current - 1))))
        return current;
    for (unsigned i = 0; i < slot_count; ++i)
        if (available & (1u << i)) return i + 1;
    return 0;
}

static void filter_slots(uintptr_t list, unsigned available, unsigned selected)
{
    for (unsigned i = 0; i < slot_count; ++i) {
        if (!(available & (1u << i))) continue;
        const uintptr_t group = group_at(list, i);
        const int show = selected == i + 1;
        show_widget(group, show);
        show_widget(group + 0x110, 0);
        /* The native mouse picker checks each row's visibility directly. */
        uint32_t rows = 0;
        if (sdk->read(group + 0xcc4d4, &rows, sizeof rows) != 0 || rows > 64) continue;
        for (unsigned row = 0; row < rows; ++row)
            show_widget(group + 0x3c8 + row * 0x3280, show);
    }
}

static void set_scroll(uintptr_t list, float fraction, float extent)
{
    const float distance = fraction * extent;
    const uintptr_t scrollbar = list + scrollbar_offset;
    float prior_fraction = 0;
    if (sdk->read(scrollbar + 0x7b8, &prior_fraction, sizeof prior_fraction) != 0 ||
        sdk->write(scrollbar + 0x7b8, &fraction, sizeof fraction) != 0) return;
    if (sdk->write(list + 0x3fe668, &distance, sizeof distance) != 0) {
        sdk->write(scrollbar + 0x7b8, &prior_fraction, sizeof prior_fraction);
        return;
    }
    next_position((void *)(list + content_offset), pair(distance ? -distance : 0.0f, 0.0f));
    refresh_scroll_thumb((void *)scrollbar);
}

static int is_multiline(uintptr_t widget)
{
    uint32_t flags = 0;
    return sdk->read(widget, &flags, sizeof flags) == 0 && ((flags >> 18) & 15u) == 8;
}

static void create_card_name(void *widget)
{
    const uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    if (building_attachment_labels && caller == game + 0x1a08364) {
        multiline_init(widget);
        set_size(widget, pair(490, 0));
    } else {
        next_label_init(widget);
    }
}

static void set_card_name(void *widget, uint32_t id)
{
    const uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    if (caller == game + 0x1a08cc9 && is_multiline((uintptr_t)widget))
        multiline_text_id(widget, id);
    else
        next_text_id(widget, id);
}

static void update_card_name_width(void *widget, float width)
{
    const uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    const int card_site = caller == game + 0x1a08374 || caller == game + 0x1a094ec ||
                          caller == game + 0x1a09621 || caller == game + 0x1a096ab ||
                          caller == game + 0x1a0979c;
    if (card_site && is_multiline((uintptr_t)widget)) return;
    next_wrap_width(widget, width);
}

static void pulse_card_name(void *widget)
{
    const uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    const int card_site = caller == game + 0x1a07754 || caller == game + 0x1a08b48 ||
                          caller == game + 0x1a09836;
    if (card_site && is_multiline((uintptr_t)widget)) return;
    next_label_pulse(widget);
}

static void resize_cards(uintptr_t list)
{
    for (unsigned group = 0; group < slot_count; ++group) {
        const uintptr_t first = group_at(list, group) + 0x3c8;
        for (unsigned index = 0; index < 64; ++index) {
            const uintptr_t row = first + index * 0x3280;
            const uintptr_t background = row + 0x110;
            const uintptr_t fill = row + 0xaa8;
            const uintptr_t name = row + 0x1e28;
            const uintptr_t node = group_at(list, group) + 0xca4c8 + index * 0x80;
            uint64_t row_size = 0, background_size = 0, fill_size = 0, name_pos = 0;
            float width = 0;
            if (sdk->read(row + 12, &row_size, sizeof row_size) != 0 || row_size != pair(584, 60))
                continue;
            const int multiline = is_multiline(name);
            if (sdk->read(background + 12, &background_size, sizeof background_size) != 0 ||
                sdk->read(fill + 12, &fill_size, sizeof fill_size) != 0 ||
                sdk->read(name + 4, &name_pos, sizeof name_pos) != 0 ||
                (!multiline && sdk->read(name + 0x28c, &width, sizeof width) != 0) ||
                background_size != row_size || fill_size != pair(572, 48) ||
                name_pos != pair(70, 22) || (!multiline && width != 490.0f)) continue;
            uintptr_t node_widget = 0;
            float previous_gap = 0;
            if (sdk->read(node, &node_widget, sizeof node_widget) == 0 && node_widget == row &&
                sdk->read(node + 0x34, &previous_gap, sizeof previous_gap) == 0 && previous_gap == 0.0f)
                sdk->write(node + 0x34, &card_gap, sizeof card_gap);
            set_size((void *)row, pair(card_width, card_height));
            set_size((void *)background, pair(card_width, card_height));
            set_size((void *)fill, pair(card_width - 12, card_height - 12));
            const uintptr_t icon_widgets[] = {row + 0xc00, row + 0xd58, row + 0xeb0};
            for (size_t i = 0; i < sizeof icon_widgets / sizeof icon_widgets[0]; ++i) {
                void *icon = (void *)icon_widgets[i];
                const float x = i == 2 ? 12.0f : 6.0f;
                set_anchor(icon, pair(0, 0.5f));
                set_pivot(icon, pair(0, 0.5f));
                next_position(icon, pair(x, 0));
            }
            set_anchor((void *)name, pair(0, 0.5f));
            set_pivot((void *)name, pair(0, 0.5f));
            if (multiline) {
                set_size((void *)name, pair(card_width - 105, 0));
                next_position((void *)name, pair(70, 0));
            } else {
                set_wrap_width((void *)name, card_width - 105);
                next_position((void *)name, pair(70, 0));
            }
        }
    }
}

static float attachment_scroll_extent(uintptr_t list, unsigned selected)
{
    if (!selected || selected > slot_count) return 0.0f;
    uint32_t count = 0;
    if (sdk->read(group_at(list, selected - 1) + 0xcc4d4, &count, sizeof count) != 0 ||
        count == 0 || count > 64) return 0.0f;

    /* Each card has a leading margin. The final card has no trailing margin. */
    const float width = count * (card_width + card_gap) * card_scale;
    return width > strip_width ? width - strip_width : 0.0f;
}

static void update_list(void *widget, float dt)
{
    const uintptr_t list = (uintptr_t)widget;
    if (!horizontal(list)) {
        next_update(widget, dt);
        return;
    }

    const int pattern = list == pattern_list;
    if (pattern_list) {
        uint32_t flags = 0;
        if (sdk->read(pattern_list - list_offset, &flags, sizeof flags) == 0 &&
            pattern != ((flags & 0x10u) != 0)) {
            next_update(widget, dt);
            return;
        }
    }
    const int switched = atomic_exchange(&drawing_pattern, pattern) != pattern;
    const unsigned request = atomic_exchange(&pending_slot, 0);
    const unsigned available = available_slots(list);
    const unsigned current = atomic_load(&selected_slot);
    const unsigned selected = choose_slot(available, request, current);
    if (switched) atomic_store(&pending_scroll_units, 0);
    if (switched || selected != current) set_scroll(list, 0.0f, 0.0f);
    filter_slots(list, available, selected);
    next_update(widget, dt);
    atomic_store(&visible_slots, available);
    atomic_store(&selected_slot, selected);
    atomic_store(&last_customize_frame, GetTickCount64());
    const int expanded = atomic_load(&stats_requested);
    void *stats = (void *)(list - list_offset + stats_offset);
    if (!pattern && stats_button_id)
        set_alpha(stats, expanded && !ballistics_ready ? 1.0f : 0.0f);
    atomic_store(&stats_frame_open, expanded && !pattern);

    float distance = 0, content_x = 0;
    if (sdk->read(list + 0x3fe668, &distance, sizeof distance) != 0 ||
        sdk->read(list + content_offset + 4, &content_x, sizeof content_x) != 0) {
        atomic_store(&scroll_thumb_units, 0);
        return;
    }

    const float extent = attachment_scroll_extent(list, selected);
    void *scrollbar = (void *)(list + scrollbar_offset);
    const unsigned scroll = atomic_exchange(&pending_scroll_units, 0);
    set_alpha(scrollbar, 0.0f);
    if (extent > 0.0f) {
        const float thumb_fraction = strip_width / (strip_width + extent);
        scroll_fraction(scrollbar, thumb_fraction);
        scroll_extent(scrollbar, extent);
        float fraction = distance / extent;
        if (!(fraction >= 0)) fraction = 0;
        if (fraction > 1) fraction = 1;
        if (scroll >= 1 && scroll <= scroll_units + 1) {
            fraction = (float)(scroll - 1) / scroll_units;
            set_scroll(list, fraction, extent);
        } else if (!(distance >= 0 && distance <= extent) || content_x != -distance) {
            set_scroll(list, fraction, extent);
        }
        atomic_store(&scroll_position_units, (unsigned)(fraction * scroll_units));
        unsigned thumb = (unsigned)(thumb_fraction * scroll_units);
        atomic_store(&scroll_thumb_units, thumb ? thumb : 1);
    } else {
        if (distance != 0.0f || content_x != 0.0f) set_scroll(list, 0.0f, 0.0f);
        scroll_extent(scrollbar, 0.0f);
        atomic_store(&scroll_thumb_units, 0);
        atomic_store(&scroll_position_units, 0);
    }
}

static int set_flow(uintptr_t list)
{
    uintptr_t fields[6] = {list + list_flow_offset};
    for (unsigned i = 1; i < 6; ++i)
        fields[i] = list + group_offset + (i - 1) * group_stride + group_flow_offset;

    uintptr_t children[330];
    size_t count = 0;
    for (unsigned i = 0; i < 6; ++i) {
        const uintptr_t parent = fields[i] - 0x20;
        uintptr_t child = 0;
        if (sdk->read(parent + 0x10, &child, sizeof child) != 0) return 0;
        for (unsigned index = 0; child; ++index) {
            const unsigned limit = i == 0 ? 5 : 65;
            uintptr_t links[3];
            if (index >= limit || child < list || child > list + 0x3fe660 ||
                sdk->read(child + 8, links, sizeof links) != 0 || links[0] != parent)
                return 0;
            children[count++] = child;
            child = links[2];
        }
    }
    const uint32_t right = flow_right, down = flow_down;
    for (unsigned i = 0; i < 6; ++i) {
        uint32_t current = 0;
        if (sdk->read(fields[i], &current, sizeof current) != 0 || current != down) return 0;
    }
    for (unsigned i = 0; i < 6; ++i) {
        if (sdk->write(fields[i], &right, sizeof right) == 0) continue;
        while (i) {
            --i;
            sdk->write(fields[i], &down, sizeof down);
        }
        return 0;
    }
    for (size_t i = 0; i < count; ++i) anchor_child((void *)children[i]);
    return 1;
}

static void place_details(void *panel)
{
    const uintptr_t details = (uintptr_t)panel + details_offset;
    uint64_t position = 0, size = 0;
    if (sdk->read(details + 4, &position, sizeof position) != 0 ||
        sdk->read(details + 12, &size, sizeof size) != 0 ||
        position != pair(0.0f, 290.0f) || size != pair(996.0f, 170.0f)) return;
    next_position((void *)details, pair(-780.0f, 544.0f));
}

static void run_fixed_preview(void *preview, uint32_t unit, float dt)
{
    /* The native picker owns requested focus. Only the camera sees mode zero. */
    const uintptr_t modes = (uintptr_t)preview + preview_modes_offset;
    const uint64_t full_weapon = 0;
    uint64_t original = 0;
    if (sdk->read(modes, &original, sizeof original) != 0 || original == 0 ||
        sdk->write(modes, &full_weapon, sizeof full_weapon) != 0) {
        next_preview(preview, unit, dt);
        return;
    }
    next_preview(preview, unit, dt);
    if (sdk->write(modes, &original, sizeof original) != 0) {
        if (preview == fixed_pattern_preview) fixed_pattern_preview = NULL;
        else fixed_preview = NULL;
        sdk->log(owner, "Fixed preview disabled: could not restore native focus state");
    }
}

static void update_fixed_preview(void *preview, uint32_t unit, float dt)
{
    const uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    if (preview && (preview == fixed_preview || preview == fixed_pattern_preview) && caller == game + 0x18e8e69)
        run_fixed_preview(preview, unit, dt);
    else
        next_preview(preview, unit, dt);
}

static void release_preview(void *preview)
{
    if (fixed_preview == preview) {
        fixed_preview = NULL;
        publish_ballistics((Ballistics){0});
    }
    if (preview == fixed_pattern_preview) {
        fixed_pattern_preview = NULL;
        pattern_list = 0;
    }
    next_preview_release(preview);
}

static void extend_footer(uintptr_t footer)
{
    const uintptr_t image = footer + footer_image_offset;
    const uintptr_t clip = footer + footer_clip_offset;
    const uintptr_t message = footer + footer_message_offset;
    const float extension = 792.0f;
    uint64_t size = 0;
    float position[2], message_position[2];
    if (sdk->read(footer + 12, &size, sizeof size) != 0 || size != pair(656, 60) ||
        sdk->read(image + 12, &size, sizeof size) != 0 || size != pair(656, 60) ||
        sdk->read(footer + 4, position, sizeof position) != 0 ||
        sdk->read(message + 4, message_position, sizeof message_position) != 0) return;

    /* The image is clipped by the footer. Widen and shift both as a unit. */
    set_size((void *)footer, pair(656 + extension, 60));
    set_size((void *)clip, pair(656 + extension, 60));
    set_size((void *)image, pair(656 + extension, 60));
    next_position((void *)footer, pair(position[0] - extension, position[1]));
    next_position((void *)message, pair(message_position[0] + extension, message_position[1]));
}

static void move_config(void *panel)
{
    const uintptr_t config = (uintptr_t)panel + config_offset;
    uint64_t position = 0;
    if (sdk->read(config + 4, &position, sizeof position) != 0 ||
        position != pair(0, 320)) return;
    set_scale((void *)config, pair(0.44f, 0.44f));
    next_position((void *)config, pair(-540.0f, -198.0f));
}

static void place_strip(uintptr_t list)
{
    set_size((void *)list, pair(strip_width, strip_height));
    set_size((void *)(list + viewport_offset), pair(strip_width, strip_height));
    set_scale((void *)(list + content_offset), pair(card_scale, card_scale));
    next_position((void *)list, pair(72.0f, -788.0f));
    next_position((void *)(list + scrollbar_offset), pair(1398.0f, -24.0f));
}

static void apply_pattern_layout(void *panel)
{
    const uintptr_t list = (uintptr_t)panel + list_offset;
    const uintptr_t preview = (uintptr_t)panel + pattern_preview_offset;
    const uintptr_t details = (uintptr_t)panel + pattern_details_offset;
    uint64_t preview_size = 0, details_position = 0;
    if (!stock_geometry(list, list + viewport_offset) ||
        sdk->read(preview + 12, &preview_size, sizeof preview_size) != 0 ||
        preview_size != pair(1080.0f, 1080.0f) || !set_flow(list)) return;

    place_strip(list);
    resize_cards(list);
    pattern_list = list;
    fixed_pattern_preview = (void *)preview;
    next_position((void *)preview, pair(-404.0f, 238.0f));
    set_scale((void *)preview, pair(preview_scale, preview_scale));
    if (sdk->read(details + 4, &details_position, sizeof details_position) == 0 &&
        details_position == pair(0, -25))
        next_position((void *)details, pair(-780.0f, 544.0f));
    extend_footer((uintptr_t)panel + pattern_footer_offset);
}

static void build_pattern_panel(void *panel)
{
    const int customize = (uintptr_t)__builtin_return_address(0) == game + build_pattern_return_rva;
    const int prior = building_attachment_labels;
    building_attachment_labels = customize;
    next_pattern_panel(panel);
    building_attachment_labels = prior;
    if (panel && customize) apply_pattern_layout(panel);
}

static void apply_layout(void *panel)
{
    const uintptr_t list = (uintptr_t)panel + list_offset;
    const uintptr_t viewport = list + viewport_offset;
    const uintptr_t preview = (uintptr_t)panel + preview_offset;
    uint64_t preview_size = 0;
    const int stock = stock_geometry(list, viewport) &&
                      sdk->read(preview + 12, &preview_size, sizeof preview_size) == 0 &&
                      preview_size == pair(1080.0f, 1080.0f) && set_flow(list);
    if (stock) {
        place_strip(list);
        next_position((void *)preview, pair(-404.0f, 238.0f));
        fixed_preview = (void *)preview;
        set_scale((void *)preview, pair(preview_scale, preview_scale));
        place_details(panel);
        move_config(panel);
        extend_footer((uintptr_t)panel + footer_offset);
        resize_cards(list);
        atomic_store(&pending_slot, 0);
        atomic_store(&selected_slot, 0);
        atomic_store(&pending_scroll_units, 0);
        atomic_store(&scroll_thumb_units, 0);
        if (stats_button_id) {
            float stats_pos[2];
            void *stats = (void *)((uintptr_t)panel + stats_offset);
            if (sdk->read((uintptr_t)stats + 4, stats_pos, sizeof stats_pos) == 0)
                next_position(stats, pair(stats_pos[0] + 671.0f, stats_pos[1] + 336.0f));
            const float stats_scale = 330.0f / 654.0f;
            set_scale(stats, pair(stats_scale, stats_scale));
            atomic_store(&stats_requested, 0);
            atomic_store(&stats_frame_open, 0);
            set_alpha(stats, 0.0f);
        }
    }
    if (!noted) {
        noted = 1;
        sdk->log(owner, stock ? "Native Customize horizontal layout applied" :
                               "Native Customize kept stock layout: unexpected widget geometry");
    }
}

static void build_bottom_panel(void *panel)
{
    const uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    const int prior = building_attachment_labels;
    building_attachment_labels = caller == game + build_panel_return_rva;
    next_panel(panel);
    building_attachment_labels = prior;
    if (panel && caller == game + build_panel_return_rva) apply_layout(panel);
}

static void ready(HfMod *mod, HfEvent event, void *user)
{
    (void)event;
    (void)user;
    size_t size = 0;
    game = sdk->module_base("game.dll", &size);
    if (!game || size < 0x1a07400 ||
        !sdk->code_matches(game + build_panel_rva, "48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 18") ||
        !sdk->code_matches(game + 0x19fdbc2, "49 8d 8e b8 4b 04 00 e8 62 10 00 00") ||
        !sdk->code_matches(game + 0x19fece1, "48 8d 8f 10 01 00 00 e8 a3 4d 00 00") ||
        !sdk->code_matches(game + 0x1a03b56, "49 8d 9d 10 01 00 00 ba 01 00 00 00") ||
        !sdk->code_matches(game + set_size_rva, "48 89 5c 24 18 48 89 6c 24 20 48 89 54 24 10") ||
        !sdk->code_matches(game + set_position_rva, "48 89 5c 24 18 48 89 6c 24 20 48 89 54 24 10") ||
        !sdk->code_matches(game + update_rva, "48 89 5c 24 20 57 48 83 ec 40 0f 29 74 24 30") ||
        !sdk->code_matches(game + 0x1a045a3, "e8 f8 30 a4 ff") ||
        !sdk->code_matches(game + 0x1a046b6, "e8 e5 2f a4 ff") ||
        !sdk->code_matches(game + 0x1a03fe2, "41 c7 85 80 e3 3f 00 02 00 00 00") ||
        !sdk->code_matches(game + 0x1a073ef, "41 c7 86 e8 a3 0c 00 02 00 00 00") ||
        !sdk->code_matches(game + 0x19fed7b, "e8 b0 61 00 00 48 8d 97 88 e7 3f 00") ||
        !sdk->code_matches(game + 0x1a050ec, "e8 4f 30 ee ff 41 80 be e2 09 00 00 01") ||
        !sdk->code_matches(game + 0x1a05138, "4d 8d be d8 0b 00 00 ba 01 00 00 00") ||
        !sdk->code_matches(game + 0x1a051b2, "e8 e9 24 a4 ff 49 8b d7 48 8b ce") ||
        !sdk->code_matches(game + 0x1a057dd, "e8 8e 41 00 00 49 8d 96 e0 24 00 00") ||
        !sdk->code_matches(game + 0x1a05805, "e8 76 54 00 00 44 89 65 af 49 8d 8e c8 fa 00 00") ||
        !sdk->code_matches(game + 0x1a06009, "48 8d 8e c8 fa 00 00 48 89 5c 24 20 41 b9 07 00 00 00") ||
        !sdk->code_matches(game + preview_update_rva, "48 8b c4 48 89 58 18 48 89 78 20 55") ||
        !sdk->code_matches(game + 0x18e8e64, "e8 c7 19 00 00 f3 0f 10 ab a0 08 00 00") ||
        !sdk->code_matches(game + preview_release_rva, "40 53 48 83 ec 30 8b 81 f0 07 00 00") ||
        !sdk->code_matches(game + set_visible_rva, "48 83 ec 28 44 8b 01 4c 8b d1") ||
        !sdk->code_matches(game + plain_init_rva, "40 53 48 83 ec 20 ba 07 00 00 00") ||
        !sdk->code_matches(game + multiline_init_rva, "40 53 48 83 ec 20 ba 08 00 00 00") ||
        !sdk->code_matches(game + 0x1a0835f, "e8 3c 2c a3 ff f3 0f 10 0d f4 f7 9b") ||
        !sdk->code_matches(game + 0x1a08cc4, "e8 c7 32 a3 ff 49 8b 06 4c 8b 48 30") ||
        !sdk->code_matches(game + plain_text_rva, "48 83 ec 28 4c 8b d9 39 91 10 01 00") ||
        !sdk->code_matches(game + multiline_text_rva, "48 83 ec 28 4c 8b d9 39 91 10 01 00") ||
        !sdk->code_matches(game + plain_pulse_rva, "40 53 48 83 ec 50 48 8b 05 9b 91 ee") ||
        !sdk->code_matches(game + set_anchor_rva, "48 83 ec 28 f3 0f 10 41 2c 4c 8b c9") ||
        !sdk->code_matches(game + set_pivot_rva, "48 83 ec 28 f3 0f 10 41 3c 4c 8b c9") ||
        !sdk->code_matches(game + wrap_width_rva, "48 83 ec 28 80 89 a0 02 00 00 20") ||
        !sdk->code_matches(game + anchor_rva, "48 83 ec 28 48 8b 51 08 4c 8b d9 8b 4a") ||
        !sdk->code_matches(game + alpha_rva, "40 57 48 83 ec 20 f3 0f 10 41 44") ||
        !sdk->code_matches(game + scale_rva, "48 89 5c 24 18 48 89 6c 24 20 48 89 54 24 10") ||
        !sdk->code_matches(game + scroll_fraction_rva, "48 89 5c 24 10 57 48 83 ec 40 48 8b d9") ||
        !sdk->code_matches(game + scroll_extent_rva, "f3 0f 10 a1 b0 07 00 00 0f 28 d1") ||
        !sdk->code_matches(game + scroll_thumb_rva, "80 b9 b5 07 00 00 00 74 19 f3 0f 10 89 bc 07")) {
        sdk->log(mod, "Native Customize test inactive: layout code did not match");
        return;
    }
    set_size = (SetPair)(game + set_size_rva);
    anchor_child = (BuildPanel)(game + anchor_rva);
    set_visible = (SetVisible)(game + set_visible_rva);
    multiline_init = (BuildPanel)(game + multiline_init_rva);
    multiline_text_id = (SetTextId)(game + multiline_text_rva);
    set_anchor = (SetPair)(game + set_anchor_rva);
    set_pivot = (SetPair)(game + set_pivot_rva);
    set_wrap_width = (SetScalar)(game + wrap_width_rva);
    set_scale = (SetPair)(game + scale_rva);
    set_alpha = (SetScalar)(game + alpha_rva);
    scroll_fraction = (SetScalar)(game + scroll_fraction_rva);
    scroll_extent = (SetScalar)(game + scroll_extent_rva);
    refresh_scroll_thumb = (BuildPanel)(game + scroll_thumb_rva);
    if (sdk->hook_ex(mod, game + set_position_rva, (void *)move_widget,
                     (void **)&next_position, 0) != 0 || !next_position ||
        sdk->hook_ex(mod, game + update_rva, (void *)update_list,
                     (void **)&next_update, 0) != 0 || !next_update) {
        sdk->log(mod, "Native Customize test inactive: scrolling hook refused");
        return;
    }
    if (sdk->hook_ex(mod, game + preview_update_rva, (void *)update_fixed_preview,
                     (void **)&next_preview, 0) != 0 || !next_preview ||
        sdk->hook_ex(mod, game + preview_release_rva, (void *)release_preview,
                     (void **)&next_preview_release, 0) != 0 || !next_preview_release) {
        sdk->log(mod, "Native Customize test inactive: preview hook refused");
        return;
    }
    if (sdk->hook_ex(mod, game + plain_init_rva, (void *)create_card_name,
                     (void **)&next_label_init, 0) != 0 || !next_label_init ||
        sdk->hook_ex(mod, game + plain_text_rva, (void *)set_card_name,
                     (void **)&next_text_id, 0) != 0 || !next_text_id ||
        sdk->hook_ex(mod, game + wrap_width_rva, (void *)update_card_name_width,
                     (void **)&next_wrap_width, 0) != 0 || !next_wrap_width ||
        sdk->hook_ex(mod, game + plain_pulse_rva, (void *)pulse_card_name,
                     (void **)&next_label_pulse, 0) != 0 || !next_label_pulse) {
        sdk->log(mod, "Native Customize test inactive: multiline label hook refused");
        return;
    }
    if (sdk->hook_ex(mod, game + build_panel_rva, (void *)build_bottom_panel,
                     (void **)&next_panel, 0) != 0 || !next_panel) {
        sdk->log(mod, "Native Customize test inactive: layout hook refused");
        return;
    }
    if (sdk->code_matches(game + build_pattern_rva, "48 89 5c 24 08 48 89 6c 24 10 48 89 74") &&
        sdk->code_matches(game + build_pattern_return_rva - 5, "e8 5c 29 00 00 48 8b d7 49 8b ce") &&
        sdk->code_matches(game + 0x1a02787, "e8 b4 59 ee ff 49 8d 96 30 b1 00 00"))
        sdk->hook_ex(mod, game + build_pattern_rva, (void *)build_pattern_panel,
                     (void **)&next_pattern_panel, 0);

    if (sdk->code_matches(game + 0x514c10, "48 85 c9 74 71 48 8b 05 7c 73 f5 02"))
        native_stock_projectile_weapon = (TypeRecord)(game + 0x514c10);
    if (sdk->code_matches(game + 0x4f32f0, "48 85 c9 74 71 48 8b 05 9c 8c f7 02"))
        native_stock_magazine = (TypeRecord)(game + 0x4f32f0);
    if (sdk->code_matches(game + 0x4fd8e0, "48 85 c9 74 6c 48 8b 05 ac e6 f6 02"))
        native_stock_rounds = (TypeRecord)(game + 0x4fd8e0);
    if (sdk->code_matches(game + 0x11ec7c0, "85 c9 75 08 48 8d 05 95 ad 5d 02 c3"))
        native_stock_projectile = (TableRecord)(game + 0x11ec7c0);
    if (sdk->code_matches(game + 0x11f8ea0, "85 c9 75 08 48 8d 05 65 e6 5c 02 c3"))
        native_stock_damage = (TableRecord)(game + 0x11f8ea0);
    ballistics_ready = sdk->projectile_row && sdk->damage_row &&
        sdk->code_matches(game + 0x509750, "40 55 48 81 ec 00 01 00 00") &&
        sdk->code_matches(game + 0x514e00, "40 56 48 81 ec 00 01 00 00") &&
        sdk->code_matches(game + 0x4f3490, "40 53 56 48 81 ec f8 00 00 00") &&
        sdk->code_matches(game + 0x4fda70, "40 56 48 81 ec 00 01 00 00") &&
        sdk->code_matches(game + 0x1a0e210, "40 55 53 56 57 41 55 48 8d ac 24") &&
        sdk->hook_ex(mod, game + 0x509750, (void *)capture_weapon_data, (void **)&native_weapon_data, 0) == 0 &&
        sdk->hook_ex(mod, game + 0x514e00, (void *)capture_projectile, (void **)&native_projectile, 0) == 0 &&
        sdk->hook_ex(mod, game + 0x4f3490, (void *)capture_magazine, (void **)&native_magazine, 0) == 0 &&
        sdk->hook_ex(mod, game + 0x4fda70, (void *)capture_rounds, (void **)&native_rounds, 0) == 0 &&
        sdk->hook_ex(mod, game + 0x1a0e210, (void *)capture_recoil, (void **)&native_recoil, 0) == 0;
    if (ballistics_ready &&
        sdk->code_matches(game + 0x1a0c7b0, "48 89 5c 24 08 55 56 57 41 54") &&
        sdk->code_matches(game + 0x1a0bd22, "e8 89 0a 00 00 f3 0f 10 05"))
        sdk->hook_ex(mod, game + 0x1a0c7b0, (void *)capture_parts, (void **)&native_resolve_parts, 0);
    sdk->log(mod, ballistics_ready ? "Customize Ballistics tab ready" : "Customize Ballistics hooks unavailable");
    const HfScreen screen = {.size = sizeof screen, .name = "Armoury Customize Controls", .draw = draw_controls};
    stats_button_id = sdk->add_screen(mod, &screen);
    if (stats_button_id) sdk->screen_show(mod, stats_button_id, 1);
    sdk->log(mod, stats_button_id ? "Native Customize stats card test ready" :
                                  "Native Customize active with stock stats visibility: button unavailable");
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi *api, HfMod *mod)
{
    if (!api || api->size < offsetof(HfApi, screen_show) + sizeof api->screen_show ||
        !api->module_base || !api->code_matches || !api->hook_ex ||
        !api->read || !api->write || !api->log || !api->on || !api->add_screen || !api->screen_show) return 1;
    sdk = api;
    owner = mod;
    return hf_on_game_loaded(mod, ready, NULL);
}



















#include "fuel_menu.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void safe_copy(char *dst, size_t cap, const char *src) {
    if (!dst || cap == 0u) {
        return;
    }
    size_t len = strlen(src);
    if (len >= cap) {
        len = cap - 1u;
    }
    memcpy(dst, src, len);
    dst[len] = '\0';
}

static bool parse_int32_token(const char *tok, int32_t *out_val) {
    if (!tok || !*tok) {
        return false;
    }
    char *end = NULL;
    long val = strtol(tok, &end, 10);
    if (end == tok || *end != '\0') {
        return false;
    }
    *out_val = (int32_t)val;
    return true;
}

static bool parse_argb_colon(const char *tok, uint32_t *out_argb) {
    unsigned a = 0, r = 0, g = 0, b = 0;
    if (!tok || sscanf(tok, "%u:%u:%u:%u", &a, &r, &g, &b) != 4) {
        return false;
    }
    if (a > 255u || r > 255u || g > 255u || b > 255u) {
        return false;
    }
    *out_argb = ((uint32_t)a << 24)
        | ((uint32_t)r << 16)
        | ((uint32_t)g << 8)
        | (uint32_t)b;
    return true;
}

static size_t split_tokens(char *line, char **tokens, size_t max_tokens) {
    size_t count = 0u;
    char *p = line;
    while (*p != '\0' && count < max_tokens) {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') {
            *p++ = '\0';
        }
        if (*p == '\0') {
            break;
        }
        tokens[count++] = p;
        while (*p != '\0' && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') {
            p++;
        }
    }
    return count;
}

static bool append_menu_item(FuelMenuPage *page, const FuelMenuItem *item) {
    size_t new_count = page->item_count + 1u;
    FuelMenuItem *grown = realloc(page->items, new_count * sizeof(FuelMenuItem));
    if (!grown) {
        return false;
    }
    page->items = grown;
    page->items[page->item_count] = *item;
    page->item_count = new_count;
    return true;
}

bool fuel_menu_parse_tsc(const char *path, FuelMenuPage *out_page) {
    if (!path || !out_page) {
        return false;
    }
    memset(out_page, 0, sizeof(*out_page));

    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return false;
    }

    char line[1024];
    while (fgets(line, (int)sizeof(line), fp) != NULL) {
        char *tokens[32];
        size_t n = split_tokens(line, tokens, 32u);
        if (n == 0u || tokens[0][0] == '/' || tokens[0][0] == '#') {
            continue;
        }

        const char *cmd = tokens[0];
        if (strcmp(cmd, "CreatePage") == 0 && n >= 2u) {
            safe_copy(out_page->page_name, sizeof(out_page->page_name), tokens[1]);
        } else if (strcmp(cmd, "SetStartPageMenuItem") == 0 && n >= 3u) {
            safe_copy(out_page->start_item, sizeof(out_page->start_item), tokens[2]);
        } else if (strncmp(cmd, "AddMenuItem", 11) == 0 && n >= 8u) {
            FuelMenuItem item;
            memset(&item, 0, sizeof(item));
            safe_copy(item.item_id, sizeof(item.item_id), tokens[2]);

            if (strcmp(cmd, "AddMenuItemFillRect") == 0) {
                item.kind = FUEL_MENU_ITEM_FILL_RECT;
                item.argb = 0xC0202834u;
            } else if (strcmp(cmd, "AddMenuItemImage") == 0) {
                item.kind = FUEL_MENU_ITEM_IMAGE;
                item.argb = 0xFF34485Eu;
            } else if (strcmp(cmd, "AddMenuItemLabelTT") == 0) {
                item.kind = FUEL_MENU_ITEM_LABEL_TT;
                item.argb = 0xE0E6EDF3u;
            } else if (strcmp(cmd, "AddMenuItemLabelDyn") == 0) {
                item.kind = FUEL_MENU_ITEM_LABEL_DYN;
                item.argb = 0xE0F2A93Bu;
            } else {
                item.kind = FUEL_MENU_ITEM_OTHER;
                item.argb = 0xD08899AAu;
            }

            /* Locate first group of 4 consecutive integer tokens (x y w h). */
            bool found_rect = false;
            for (size_t i = 2u; i + 3u < n; ++i) {
                int32_t vx = 0, vy = 0, vw = 0, vh = 0;
                if (parse_int32_token(tokens[i], &vx)
                    && parse_int32_token(tokens[i + 1u], &vy)
                    && parse_int32_token(tokens[i + 2u], &vw)
                    && parse_int32_token(tokens[i + 3u], &vh)) {
                    item.x = vx;
                    item.y = vy;
                    item.w = vw;
                    item.h = vh;
                    found_rect = true;

                    /* Pick first A:R:G:B token after geometry if present. */
                    for (size_t c = i + 4u; c < n; ++c) {
                        uint32_t argb = 0;
                        if (parse_argb_colon(tokens[c], &argb)) {
                            item.argb = argb;
                            break;
                        }
                    }
                    if (i > 2u && strcmp(tokens[i - 1u], "GROUP_GLOBAL") != 0) {
                        safe_copy(item.extra_ref, sizeof(item.extra_ref), tokens[i - 1u]);
                    }
                    break;
                }
            }

            if (found_rect && !append_menu_item(out_page, &item)) {
                fclose(fp);
                fuel_menu_free_page(out_page);
                return false;
            }
        }
    }

    fclose(fp);
    return out_page->page_name[0] != '\0' || out_page->item_count > 0u;
}

void fuel_menu_free_page(FuelMenuPage *page) {
    if (!page) {
        return;
    }
    free(page->items);
    memset(page, 0, sizeof(*page));
}

void fuel_menu_map_rect_to_screen(
    const FuelUiViewport *vp,
    int32_t vx,
    int32_t vy,
    int32_t vw,
    int32_t vh,
    int32_t *ox,
    int32_t *oy,
    int32_t *ow,
    int32_t *oh
) {
    if (!vp || !ox || !oy || !ow || !oh) {
        return;
    }
    double fx = vp->offset_x + (double)vx * vp->scale;
    double fy = vp->offset_y + (double)vy * vp->scale;
    double fw = (double)vw * vp->scale;
    double fh = (double)vh * vp->scale;

    *ox = (int32_t)(fx + (fx >= 0.0 ? 0.5 : -0.5));
    *oy = (int32_t)(fy + (fy >= 0.0 ? 0.5 : -0.5));
    *ow = (int32_t)(fw + 0.5);
    *oh = (int32_t)(fh + 0.5);
}

static uint32_t read_le32_u(const uint8_t *p) {
    return (uint32_t)p[0]
        | ((uint32_t)p[1] << 8)
        | ((uint32_t)p[2] << 16)
        | ((uint32_t)p[3] << 24);
}

size_t fuel_menu_render_page(
    FuelGfxContext *ctx,
    const FuelMenuPage *page,
    const FuelDpcBlockObjects *lmenu_objs
) {
    if (!ctx || !page) {
        return 0u;
    }

    /* Dark slate clear outside viewport (letterbox/pillarbox bars on non-16:9 panels). */
    fuel_gfx_clear(ctx, 0xFF0A0D12u);

    /* Virtual 1280x720 canvas backdrop inside runtime viewport. */
    int32_t cx = 0, cy = 0, cw = 0, ch = 0;
    fuel_menu_map_rect_to_screen(
        &ctx->ui_viewport,
        0,
        0,
        (int32_t)FUEL_VIRTUAL_UI_WIDTH,
        (int32_t)FUEL_VIRTUAL_UI_HEIGHT,
        &cx, &cy, &cw, &ch
    );
    fuel_gfx_draw_rect(ctx, cx, cy, cw, ch, 0xFF141B24u, false);

    size_t drawn = 0u;
    for (size_t i = 0; i < page->item_count; ++i) {
        const FuelMenuItem *it = &page->items[i];
        int32_t sx = 0, sy = 0, sw = 0, sh = 0;
        fuel_menu_map_rect_to_screen(&ctx->ui_viewport, it->x, it->y, it->w, it->h, &sx, &sy, &sw, &sh);
        if (sw > 0 && sh > 0) {
            fuel_gfx_draw_rect(ctx, sx, sy, sw, sh, it->argb, true);
            drawn++;
        }
    }

    /* If LMENU.DPC DXT1 object (0x57b1f99e) is available, decode & composite its base level. */
    const FuelDpcObject *tex_obj = fuel_dpc_find_object(lmenu_objs, 0x57b1f99eu, 0u);
    if (tex_obj && tex_obj->link_size >= 18u && tex_obj->payload && tex_obj->payload_size >= 2048u) {
        uint32_t tex_w = read_le32_u(tex_obj->link_data + 6u);
        uint32_t tex_h = read_le32_u(tex_obj->link_data + 10u);
        if (tex_w > 0u && tex_h > 0u && tex_w <= 2048u && tex_h <= 2048u) {
            int32_t tx = 0, ty = 0, tw = 0, th = 0;
            fuel_menu_map_rect_to_screen(
                &ctx->ui_viewport, 24, 24, (int32_t)tex_w, (int32_t)tex_h, &tx, &ty, &tw, &th
            );
            if (fuel_gfx_draw_bc1_tex(
                    ctx, tx, ty, tw, th, tex_obj->payload, tex_obj->payload_size, tex_w, tex_h)) {
                drawn++;
            }
        }
    }

    fuel_gfx_present(ctx);
    return drawn;
}

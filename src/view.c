#include <stdlib.h>

#include <wlr/types/wlr_xdg_shell.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/util/edges.h>
#include <wlr/util/log.h>

#include "nonos/server.h"
#include "nonos/view.h"

static const int nonos_border = 4;
static const int nonos_titlebar = 28;
static const int nonos_button = 14;
static const int nonos_button_margin = 6;
static const int nonos_button_gap = 6;
static const int nonos_min_content_w = 120;
static const int nonos_min_content_h = 60;

static const float nonos_frame_color[4] = {0.08f, 0.08f, 0.08f, 1.0f};
static const float nonos_titlebar_active[4] = {0.16f, 0.18f, 0.20f, 1.0f};
static const float nonos_titlebar_inactive[4] = {0.12f, 0.12f, 0.12f, 1.0f};
static const float nonos_button_close_color[4] = {0.85f, 0.25f, 0.25f, 1.0f};
static const float nonos_button_max_color[4] = {0.25f, 0.75f, 0.35f, 1.0f};
static const float nonos_button_min_color[4] = {0.80f, 0.75f, 0.20f, 1.0f};

void nonos_view_min_frame_size(int *min_w, int *min_h) {
    if (min_w) {
        *min_w = nonos_min_content_w + nonos_border * 2;
    }
    if (min_h) {
        *min_h = nonos_min_content_h + nonos_titlebar + nonos_border * 2;
    }
}

static void view_layout(struct nonos_view *view) {
    if (!view->frame_rect || !view->titlebar_rect) {
        return;
    }

    wlr_scene_rect_set_size(view->frame_rect,
                            view->frame_width,
                            view->frame_height);

    wlr_scene_rect_set_size(view->titlebar_rect,
                            view->frame_width,
                            nonos_titlebar);

    wlr_scene_node_set_position(&view->titlebar_rect->node, 0, 0);

    int btn_y = (nonos_titlebar - nonos_button) / 2;
    int close_x = view->frame_width - nonos_border - nonos_button_margin - nonos_button;
    int max_x = close_x - nonos_button_gap - nonos_button;
    int min_x = max_x - nonos_button_gap - nonos_button;

    wlr_scene_rect_set_size(view->button_close, nonos_button, nonos_button);
    wlr_scene_rect_set_size(view->button_maximize, nonos_button, nonos_button);
    wlr_scene_rect_set_size(view->button_minimize, nonos_button, nonos_button);

    wlr_scene_node_set_position(&view->button_close->node, close_x, btn_y);
    wlr_scene_node_set_position(&view->button_maximize->node, max_x, btn_y);
    wlr_scene_node_set_position(&view->button_minimize->node, min_x, btn_y);

    wlr_scene_node_set_position(&view->content_tree->node,
                                nonos_border,
                                nonos_titlebar + nonos_border);
}

void nonos_view_apply_size(struct nonos_view *view, int content_w, int content_h,
                           bool request) {
    if (content_w < nonos_min_content_w) {
        content_w = nonos_min_content_w;
    }
    if (content_h < nonos_min_content_h) {
        content_h = nonos_min_content_h;
    }

    view->content_width = content_w;
    view->content_height = content_h;
    view->frame_width = content_w + nonos_border * 2;
    view->frame_height = content_h + nonos_titlebar + nonos_border * 2;

    view_layout(view);

    if (request && view->xdg_surface && view->xdg_surface->toplevel) {
        wlr_xdg_toplevel_set_size(view->xdg_surface->toplevel,
                                  content_w,
                                  content_h);
    }
}

void nonos_view_set_frame(struct nonos_view *view, int x, int y,
                          int frame_w, int frame_h, bool request) {
    int content_w = frame_w - nonos_border * 2;
    int content_h = frame_h - nonos_titlebar - nonos_border * 2;

    view->x = x;
    view->y = y;
    wlr_scene_node_set_position(&view->frame_tree->node, x, y);
    nonos_view_apply_size(view, content_w, content_h, request);
}

static void view_set_focused(struct nonos_view *view, bool focused) {
    if (!view->titlebar_rect) {
        return;
    }

    if (focused) {
        wlr_scene_rect_set_color(view->titlebar_rect, nonos_titlebar_active);
    } else {
        wlr_scene_rect_set_color(view->titlebar_rect, nonos_titlebar_inactive);
    }
}

void nonos_view_focus(struct nonos_view *view) {
    struct nonos_server *server = view->server;

    if (server->focused_view && server->focused_view != view) {
        view_set_focused(server->focused_view, false);
    }

    server->focused_view = view;
    view_set_focused(view, true);

    wlr_scene_node_raise_to_top(&view->frame_tree->node);

    struct wlr_keyboard *keyboard =
        wlr_seat_get_keyboard(server->seat);

    if (keyboard && view->xdg_surface && view->xdg_surface->surface) {
        wlr_seat_keyboard_notify_enter(
            server->seat,
            view->xdg_surface->surface,
            keyboard->keycodes,
            keyboard->num_keycodes,
            &keyboard->modifiers);
    }
}

struct nonos_view *nonos_view_from_node(struct wlr_scene_node *node) {
    while (node) {
        if (node->data) {
            return node->data;
        }
        node = node->parent ? &node->parent->node : NULL;
    }
    return NULL;
}

struct nonos_view *nonos_view_at(struct nonos_server *server,
                                 double lx, double ly) {
    double nx = 0.0;
    double ny = 0.0;
    struct wlr_scene_node *node =
        wlr_scene_node_at(&server->scene_root->node, lx, ly, &nx, &ny);

    if (!node) {
        return NULL;
    }

    return nonos_view_from_node(node);
}

enum nonos_deco_part nonos_view_part_at(struct nonos_view *view,
                                        double lx, double ly) {
    double local_x = lx - view->x;
    double local_y = ly - view->y;

    if (local_x < 0 || local_y < 0 ||
        local_x >= view->frame_width ||
        local_y >= view->frame_height) {
        return NONOS_DECO_NONE;
    }

    int btn_y = (nonos_titlebar - nonos_button) / 2;
    int close_x = view->frame_width - nonos_border - nonos_button_margin - nonos_button;
    int max_x = close_x - nonos_button_gap - nonos_button;
    int min_x = max_x - nonos_button_gap - nonos_button;

    if (local_y >= btn_y && local_y < btn_y + nonos_button) {
        if (local_x >= close_x && local_x < close_x + nonos_button) {
            return NONOS_DECO_BUTTON_CLOSE;
        }
        if (local_x >= max_x && local_x < max_x + nonos_button) {
            return NONOS_DECO_BUTTON_MAXIMIZE;
        }
        if (local_x >= min_x && local_x < min_x + nonos_button) {
            return NONOS_DECO_BUTTON_MINIMIZE;
        }
    }

    if (local_x < nonos_border ||
        local_x >= view->frame_width - nonos_border ||
        local_y < nonos_border ||
        local_y >= view->frame_height - nonos_border) {
        return NONOS_DECO_BORDER;
    }

    if (local_y < nonos_titlebar) {
        return NONOS_DECO_TITLEBAR;
    }

    return NONOS_DECO_CLIENT;
}

uint32_t nonos_view_resize_edges(struct nonos_view *view,
                                 double lx, double ly) {
    double local_x = lx - view->x;
    double local_y = ly - view->y;
    uint32_t edges = 0;

    if (local_x < 0 || local_y < 0 ||
        local_x >= view->frame_width ||
        local_y >= view->frame_height) {
        return 0;
    }

    if (local_x < nonos_border) {
        edges |= WLR_EDGE_LEFT;
    } else if (local_x >= view->frame_width - nonos_border) {
        edges |= WLR_EDGE_RIGHT;
    }

    if (local_y < nonos_border) {
        edges |= WLR_EDGE_TOP;
    } else if (local_y >= view->frame_height - nonos_border) {
        edges |= WLR_EDGE_BOTTOM;
    }

    return edges;
}

static void handle_view_map(struct wl_listener *listener, void *data) {
    struct nonos_view *view =
        wl_container_of(listener, view, map);

    wlr_log(WLR_INFO, "View mapped");

    nonos_view_focus(view);
}

static void handle_view_unmap(struct wl_listener *listener, void *data) {
    struct nonos_view *view =
        wl_container_of(listener, view, unmap);

    wlr_log(WLR_INFO, "View unmapped");
}

static void handle_view_commit(struct wl_listener *listener, void *data) {
    struct nonos_view *view =
        wl_container_of(listener, view, commit);

    struct wlr_box geometry = {0};
    wlr_xdg_surface_get_geometry(view->xdg_surface, &geometry);

    if (geometry.width <= 0 || geometry.height <= 0) {
        return;
    }

    nonos_view_apply_size(view, geometry.width, geometry.height, false);
}

static void handle_view_destroy(struct wl_listener *listener, void *data) {
    struct nonos_view *view =
        wl_container_of(listener, view, destroy);

    wlr_log(WLR_INFO, "View destroyed");

    wl_list_remove(&view->map.link);
    wl_list_remove(&view->unmap.link);
    wl_list_remove(&view->destroy.link);
    wl_list_remove(&view->commit.link);
    wl_list_remove(&view->link);

    if (view->server->focused_view == view) {
        view->server->focused_view = NULL;
    }

    wlr_scene_node_destroy(&view->frame_tree->node);

    free(view);
}

static void handle_new_xdg_surface(
    struct wl_listener *listener,
    void *data
) {
    struct nonos_server *server =
        wl_container_of(listener, server, new_xdg_surface);

    struct wlr_xdg_surface *xdg_surface = data;

    if (xdg_surface->role != WLR_XDG_SURFACE_ROLE_TOPLEVEL) {
        return;
    }

    wlr_log(WLR_INFO, "New XDG toplevel surface");

    struct nonos_view *view = calloc(1, sizeof(*view));
    view->server = server;
    view->xdg_surface = xdg_surface;
    view->x = server->next_view_x;
    view->y = server->next_view_y;
    server->next_view_x += 32;
    server->next_view_y += 32;

    xdg_surface->data = view;

    view->frame_tree = wlr_scene_tree_create(server->scene_root);
    if (!view->frame_tree) {
        wlr_log(WLR_ERROR, "Failed to create frame tree");
        free(view);
        return;
    }
    view->frame_tree->node.data = view;

    view->frame_rect =
        wlr_scene_rect_create(view->frame_tree,
                              1, 1, nonos_frame_color);
    view->titlebar_rect =
        wlr_scene_rect_create(view->frame_tree,
                              1, 1, nonos_titlebar_inactive);
    view->button_close =
        wlr_scene_rect_create(view->frame_tree,
                              1, 1, nonos_button_close_color);
    view->button_maximize =
        wlr_scene_rect_create(view->frame_tree,
                              1, 1, nonos_button_max_color);
    view->button_minimize =
        wlr_scene_rect_create(view->frame_tree,
                              1, 1, nonos_button_min_color);

    view->content_tree =
        wlr_scene_xdg_surface_create(view->frame_tree, xdg_surface);

    if (!view->content_tree) {
        wlr_log(WLR_ERROR, "Failed to create scene xdg surface");
        wlr_scene_node_destroy(&view->frame_tree->node);
        free(view);
        return;
    }

    wlr_scene_node_set_position(&view->frame_tree->node, view->x, view->y);
    nonos_view_apply_size(view, 640, 400, false);

    view->map.notify = handle_view_map;
    wl_signal_add(
        &xdg_surface->surface->events.map,
        &view->map
    );

    view->unmap.notify = handle_view_unmap;
    wl_signal_add(
        &xdg_surface->surface->events.unmap,
        &view->unmap
    );

    view->commit.notify = handle_view_commit;
    wl_signal_add(
        &xdg_surface->surface->events.commit,
        &view->commit
    );

    view->destroy.notify = handle_view_destroy;
    wl_signal_add(
        &xdg_surface->events.destroy,
        &view->destroy
    );

    wl_list_insert(&server->views, &view->link);
}

void nonos_view_init(struct nonos_server *server) {
    server->xdg_shell =
        wlr_xdg_shell_create(server->display, 1);

    server->new_xdg_surface.notify =
        handle_new_xdg_surface;

    wl_signal_add(
        &server->xdg_shell->events.new_surface,
        &server->new_xdg_surface
    );
}

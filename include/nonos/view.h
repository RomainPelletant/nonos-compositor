#pragma once

#include <stdbool.h>
#include <wayland-server-core.h>
#include <wlr/types/wlr_xdg_shell.h>
#include <wlr/types/wlr_scene.h>

struct nonos_server;

enum nonos_deco_part {
    NONOS_DECO_NONE = 0,
    NONOS_DECO_TITLEBAR,
    NONOS_DECO_BUTTON_CLOSE,
    NONOS_DECO_BUTTON_MAXIMIZE,
    NONOS_DECO_BUTTON_MINIMIZE,
    NONOS_DECO_BORDER,
    NONOS_DECO_CLIENT,
};

struct nonos_view {
    struct nonos_server *server;

    struct wlr_xdg_surface *xdg_surface;
    struct wlr_scene_tree *frame_tree;
    struct wlr_scene_tree *content_tree;
    struct wlr_scene_rect *frame_rect;
    struct wlr_scene_rect *titlebar_rect;
    struct wlr_scene_rect *button_close;
    struct wlr_scene_rect *button_maximize;
    struct wlr_scene_rect *button_minimize;

    int x;
    int y;
    int content_width;
    int content_height;
    int frame_width;
    int frame_height;
    bool maximized;
    bool minimized;
    int restore_x;
    int restore_y;
    int restore_content_width;
    int restore_content_height;

    struct wl_listener map;
    struct wl_listener unmap;
    struct wl_listener destroy;
    struct wl_listener commit;

    struct wl_list link;
};

void nonos_view_init(struct nonos_server *server);
void nonos_view_focus(struct nonos_view *view);
struct nonos_view *nonos_view_at(struct nonos_server *server, double lx, double ly);
struct nonos_view *nonos_view_from_node(struct wlr_scene_node *node);
enum nonos_deco_part nonos_view_part_at(struct nonos_view *view, double lx, double ly);
uint32_t nonos_view_resize_edges(struct nonos_view *view, double lx, double ly);
void nonos_view_apply_size(struct nonos_view *view, int content_w, int content_h, bool request);
void nonos_view_set_frame(struct nonos_view *view, int x, int y, int frame_w, int frame_h, bool request);
void nonos_view_min_frame_size(int *min_w, int *min_h);

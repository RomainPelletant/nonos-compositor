#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <wayland-server-core.h>
#include <wlr/backend.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_output_layout.h>
#include <wlr/types/wlr_xdg_shell.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_scene.h>

struct wlr_cursor;
struct wlr_xcursor_manager;
struct nonos_view;

enum nonos_cursor_mode {
    NONOS_CURSOR_PASSTHROUGH = 0,
    NONOS_CURSOR_MOVE,
    NONOS_CURSOR_RESIZE,
};

struct nonos_server {
    struct wl_display *display;
    struct wlr_backend *backend;
    struct wlr_compositor *compositor;
    struct wlr_seat *seat;
    struct wlr_output_layout *output_layout;
    struct wlr_xdg_shell *xdg_shell;
    struct wlr_renderer *renderer;
    struct wlr_allocator *allocator;
    struct wl_listener new_output;
    struct wlr_scene *scene;
    struct wlr_scene_tree *scene_root;

    struct wl_list views;
    struct nonos_view *focused_view;

    struct wlr_cursor *cursor;
    struct wlr_xcursor_manager *cursor_mgr;
    struct wl_listener new_input;
    struct wl_listener cursor_motion;
    struct wl_listener cursor_motion_absolute;
    struct wl_listener cursor_button;
    struct wl_listener cursor_axis;
    struct wl_listener cursor_frame;

    enum nonos_cursor_mode cursor_mode;
    struct nonos_view *grabbed_view;
    double grab_x;
    double grab_y;
    int grab_view_x;
    int grab_view_y;
    int grab_view_width;
    int grab_view_height;
    uint32_t resize_edges;

    int next_view_x;
    int next_view_y;

    struct wl_listener new_xdg_surface;
};

void nonos_xdg_shell_init(struct nonos_server *server);

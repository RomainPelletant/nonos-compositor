#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_xcursor_manager.h>
#include <wlr/types/wlr_input_device.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_xdg_shell.h>
#include <wlr/types/wlr_output_layout.h>
#include <wlr/util/edges.h>

#include "nonos/input.h"
#include "nonos/server.h"
#include "nonos/view.h"

static void process_cursor_motion(struct nonos_server *server,
                                  uint32_t time_msec) {
    if (server->cursor_mode == NONOS_CURSOR_MOVE && server->grabbed_view) {
        double dx = server->cursor->x - server->grab_x;
        double dy = server->cursor->y - server->grab_y;
        int nx = server->grab_view_x + (int)dx;
        int ny = server->grab_view_y + (int)dy;

        server->grabbed_view->x = nx;
        server->grabbed_view->y = ny;
        wlr_scene_node_set_position(&server->grabbed_view->frame_tree->node,
                                    nx, ny);
        return;
    }

    if (server->cursor_mode == NONOS_CURSOR_RESIZE && server->grabbed_view) {
        double dx = server->cursor->x - server->grab_x;
        double dy = server->cursor->y - server->grab_y;

        int new_x = server->grab_view_x;
        int new_y = server->grab_view_y;
        int new_w = server->grab_view_width;
        int new_h = server->grab_view_height;

        if (server->resize_edges & WLR_EDGE_LEFT) {
            new_x += (int)dx;
            new_w -= (int)dx;
        }
        if (server->resize_edges & WLR_EDGE_RIGHT) {
            new_w += (int)dx;
        }
        if (server->resize_edges & WLR_EDGE_TOP) {
            new_y += (int)dy;
            new_h -= (int)dy;
        }
        if (server->resize_edges & WLR_EDGE_BOTTOM) {
            new_h += (int)dy;
        }

        int min_w = 0;
        int min_h = 0;
        nonos_view_min_frame_size(&min_w, &min_h);

        if (new_w < min_w) {
            if (server->resize_edges & WLR_EDGE_LEFT) {
                new_x = server->grab_view_x + (server->grab_view_width - min_w);
            }
            new_w = min_w;
        }

        if (new_h < min_h) {
            if (server->resize_edges & WLR_EDGE_TOP) {
                new_y = server->grab_view_y + (server->grab_view_height - min_h);
            }
            new_h = min_h;
        }

        nonos_view_set_frame(server->grabbed_view,
                             new_x, new_y, new_w, new_h, true);
        return;
    }

    double sx = 0.0;
    double sy = 0.0;
    struct wlr_scene_node *node =
        wlr_scene_node_at(&server->scene_root->node,
                          server->cursor->x,
                          server->cursor->y,
                          &sx, &sy);

    if (!node) {
        wlr_seat_pointer_clear_focus(server->seat);
        return;
    }

    if (node->type == WLR_SCENE_NODE_BUFFER) {
        struct wlr_scene_buffer *buffer =
            wlr_scene_buffer_from_node(node);
        struct wlr_scene_surface *scene_surface =
            wlr_scene_surface_try_from_buffer(buffer);

        if (scene_surface && scene_surface->surface) {
            wlr_seat_pointer_notify_enter(server->seat,
                                          scene_surface->surface,
                                          sx, sy);
            wlr_seat_pointer_notify_motion(server->seat,
                                           time_msec,
                                           sx, sy);
            return;
        }
    }

    wlr_seat_pointer_clear_focus(server->seat);
}

static void handle_cursor_motion(struct wl_listener *listener, void *data) {
    struct nonos_server *server =
        wl_container_of(listener, server, cursor_motion);
    struct wlr_event_pointer_motion *event = data;

    wlr_cursor_move(server->cursor, event->device,
                    event->delta_x, event->delta_y);

    process_cursor_motion(server, event->time_msec);
}

static void handle_cursor_motion_absolute(struct wl_listener *listener,
                                          void *data) {
    struct nonos_server *server =
        wl_container_of(listener, server, cursor_motion_absolute);
    struct wlr_event_pointer_motion_absolute *event = data;

    wlr_cursor_warp_absolute(server->cursor, event->device,
                             event->x, event->y);

    process_cursor_motion(server, event->time_msec);
}

static void handle_cursor_button(struct wl_listener *listener, void *data) {
    struct nonos_server *server =
        wl_container_of(listener, server, cursor_button);
    struct wlr_event_pointer_button *event = data;

    process_cursor_motion(server, event->time_msec);

    wlr_seat_pointer_notify_button(server->seat,
                                   event->time_msec,
                                   event->button,
                                   event->state);

    if (event->state == WLR_BUTTON_RELEASED) {
        server->cursor_mode = NONOS_CURSOR_PASSTHROUGH;
        server->grabbed_view = NULL;
        server->resize_edges = 0;
        return;
    }

    struct nonos_view *view =
        nonos_view_at(server, server->cursor->x, server->cursor->y);
    if (!view || view->minimized) {
        return;
    }

    nonos_view_focus(view);

    enum nonos_deco_part part =
        nonos_view_part_at(view, server->cursor->x, server->cursor->y);

    if (part == NONOS_DECO_CLIENT || part == NONOS_DECO_NONE) {
        return;
    }

    if (part == NONOS_DECO_BUTTON_CLOSE) {
        wlr_xdg_toplevel_send_close(view->xdg_surface->toplevel);
        return;
    }

    if (part == NONOS_DECO_BUTTON_MINIMIZE) {
        view->minimized = !view->minimized;
        wlr_scene_node_set_enabled(&view->frame_tree->node,
                                   !view->minimized);
        if (!view->minimized) {
            nonos_view_focus(view);
        }
        return;
    }

    if (part == NONOS_DECO_BUTTON_MAXIMIZE) {
        if (!view->maximized) {
            const struct wlr_box *box =
                wlr_output_layout_get_box(server->output_layout, NULL);
            if (!box) {
                return;
            }
            view->restore_x = view->x;
            view->restore_y = view->y;
            view->restore_content_width = view->content_width;
            view->restore_content_height = view->content_height;
            view->maximized = true;
            nonos_view_set_frame(view, box->x, box->y,
                                 box->width, box->height, true);
        } else {
            view->maximized = false;
            view->x = view->restore_x;
            view->y = view->restore_y;
            wlr_scene_node_set_position(&view->frame_tree->node,
                                        view->x, view->y);
            nonos_view_apply_size(view,
                                  view->restore_content_width,
                                  view->restore_content_height,
                                  true);
        }
        return;
    }

    if (part == NONOS_DECO_TITLEBAR) {
        server->cursor_mode = NONOS_CURSOR_MOVE;
        server->grabbed_view = view;
        server->grab_x = server->cursor->x;
        server->grab_y = server->cursor->y;
        server->grab_view_x = view->x;
        server->grab_view_y = view->y;
        return;
    }

    if (part == NONOS_DECO_BORDER) {
        uint32_t edges =
            nonos_view_resize_edges(view, server->cursor->x, server->cursor->y);
        if (edges == 0) {
            return;
        }
        server->cursor_mode = NONOS_CURSOR_RESIZE;
        server->grabbed_view = view;
        server->grab_x = server->cursor->x;
        server->grab_y = server->cursor->y;
        server->grab_view_x = view->x;
        server->grab_view_y = view->y;
        server->grab_view_width = view->frame_width;
        server->grab_view_height = view->frame_height;
        server->resize_edges = edges;
        return;
    }
}

static void handle_cursor_axis(struct wl_listener *listener, void *data) {
    struct nonos_server *server =
        wl_container_of(listener, server, cursor_axis);
    struct wlr_event_pointer_axis *event = data;

    wlr_seat_pointer_notify_axis(server->seat,
                                 event->time_msec,
                                 event->orientation,
                                 event->delta,
                                 event->delta_discrete,
                                 event->source);
}

static void handle_cursor_frame(struct wl_listener *listener, void *data) {
    struct nonos_server *server =
        wl_container_of(listener, server, cursor_frame);
    wlr_seat_pointer_notify_frame(server->seat);
}

static void handle_new_input(struct wl_listener *listener, void *data) {
    struct nonos_server *server =
        wl_container_of(listener, server, new_input);
    struct wlr_input_device *device = data;

    if (device->type == WLR_INPUT_DEVICE_POINTER) {
        wlr_cursor_attach_input_device(server->cursor, device);
        wlr_xcursor_manager_set_cursor_image(server->cursor_mgr,
                                             "left_ptr",
                                             server->cursor);
        return;
    }
}

void nonos_input_init(struct nonos_server *server) {
    server->cursor = wlr_cursor_create();
    wlr_cursor_attach_output_layout(server->cursor, server->output_layout);

    server->cursor_mgr = wlr_xcursor_manager_create(NULL, 24);
    wlr_xcursor_manager_load(server->cursor_mgr, 1);
    wlr_xcursor_manager_set_cursor_image(server->cursor_mgr,
                                         "left_ptr",
                                         server->cursor);

    server->cursor_motion.notify = handle_cursor_motion;
    wl_signal_add(&server->cursor->events.motion,
                  &server->cursor_motion);

    server->cursor_motion_absolute.notify = handle_cursor_motion_absolute;
    wl_signal_add(&server->cursor->events.motion_absolute,
                  &server->cursor_motion_absolute);

    server->cursor_button.notify = handle_cursor_button;
    wl_signal_add(&server->cursor->events.button,
                  &server->cursor_button);

    server->cursor_axis.notify = handle_cursor_axis;
    wl_signal_add(&server->cursor->events.axis,
                  &server->cursor_axis);

    server->cursor_frame.notify = handle_cursor_frame;
    wl_signal_add(&server->cursor->events.frame,
                  &server->cursor_frame);

    server->new_input.notify = handle_new_input;
    wl_signal_add(&server->backend->events.new_input,
                  &server->new_input);

    server->cursor_mode = NONOS_CURSOR_PASSTHROUGH;
}

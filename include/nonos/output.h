#pragma once

#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_output_layout.h>
#include <wayland-server-core.h>

struct nonos_server;

void nonos_output_init(struct nonos_server *server);


struct nonos_output {
    struct nonos_server *server;
    struct wlr_output *wlr_output;
    struct wlr_scene_output *scene_output;

    struct wl_listener frame;
    struct wl_listener destroy;
};
#include "nonos/server.h"
#include "nonos/view.h"
#include "nonos/output.h"
#include "nonos/input.h"
#include <wlr/backend.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_output_layout.h>
#include <wlr/types/wlr_subcompositor.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_shm.h>
#include <wlr/types/wlr_output.h>
#include <wayland-server-core.h>
#include <wayland-client-protocol.h>
#include <wlr/render/wlr_renderer.h>
#include <wlr/types/wlr_data_device.h>
#include <wlr/backend.h>
#include <wlr/util/log.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/render/allocator.h>

static const enum wl_shm_format shm_formats[] = {
    WL_SHM_FORMAT_ARGB8888,
    WL_SHM_FORMAT_XRGB8888,
};

void nonos_xdg_shell_init(struct nonos_server *server);

bool nonos_server_init(struct nonos_server *s) {
    memset(s, 0, sizeof(*s));
    wl_list_init(&s->views);
    s->next_view_x = 60;
    s->next_view_y = 60;

    wlr_log_init(WLR_DEBUG, NULL);

    /* 1. Wayland display */
    s->display = wl_display_create();
    if (!s->display) {
        wlr_log(WLR_ERROR, "Failed to create wl_display");
        return false;
    }

    /* 2. Backend (X11 car session X11) */
    s->backend = wlr_backend_autocreate(s->display, NULL);
    if (!s->backend) {
        wlr_log(WLR_ERROR, "Failed to create backend");
        return false;
    }

    /* 3. Renderer — AVANT backend_start */
    s->renderer = wlr_renderer_autocreate(s->backend);
    if (!s->renderer) {
        wlr_log(WLR_ERROR, "Failed to create renderer");
        return false;
    }

    /* 4. Allocator — AVANT backend_start */
    s->allocator = wlr_allocator_autocreate(s->backend, s->renderer);
    if (!s->allocator) {
        wlr_log(WLR_ERROR, "Failed to create allocator");
        return false;
    }

    /* 5. Core globals */
    s->compositor = wlr_compositor_create(s->display, 5, s->renderer);
    if (!s->compositor) {
        wlr_log(WLR_ERROR, "Failed to create compositor");
        return false;
    }

    wlr_subcompositor_create(s->display);
    wlr_data_device_manager_create(s->display);
    wlr_shm_create_with_renderer(s->display, 1, s->renderer);

    /* 6. Output layout + scene */
    s->output_layout = wlr_output_layout_create();
    if (!s->output_layout) {
        wlr_log(WLR_ERROR, "Failed to create output layout");
        return false;
    }

    s->scene = wlr_scene_create();
    if (!s->scene) {
        wlr_log(WLR_ERROR, "Failed to create scene");
        return false;
    }

    s->scene_root = &s->scene->tree;

    wlr_scene_attach_output_layout(s->scene, s->output_layout);

    /* 7. Output listener AVANT backend_start */
    nonos_output_init(s);

    /* 8. Wayland socket */
    const char *socket = wl_display_add_socket_auto(s->display);
    if (!socket) {
        wlr_log(WLR_ERROR, "Failed to create Wayland socket");
        return false;
    }

    setenv("WAYLAND_DISPLAY", socket, 1);

    /* 9. Seat */
    s->seat = wlr_seat_create(s->display, "seat0");
    if (!s->seat) {
        wlr_log(WLR_ERROR, "Failed to create seat");
        return false;
    }

    wlr_seat_set_capabilities(
        s->seat,
        WL_SEAT_CAPABILITY_POINTER |
        WL_SEAT_CAPABILITY_KEYBOARD
    );

    /* 9b. Input (cursor/pointer) */
    nonos_input_init(s);

    /* 10. XDG shell */
    nonos_view_init(s);

    /* 11. START backend (new_output peut arriver ici) */
    if (!wlr_backend_start(s->backend)) {
        wlr_log(WLR_ERROR, "Failed to start backend");
        return false;
    }

    wlr_log(WLR_INFO, "Nonos compositor running on %s", socket);
    return true;
}

// bool nonos_server_init(struct nonos_server *s) {
//     /* IMPORTANT : zero-init pour les wl_listener */
//     memset(s, 0, sizeof(*s));

//     /* Wayland display */
//     s->display = wl_display_create();
//     if (!s->display) {
//         wlr_log(WLR_ERROR, "Failed to create wl_display");
//         return false;
//     }

//     /* Backend */
//     s->backend = wlr_backend_autocreate(s->display, NULL);
//     if (!s->backend) {
//         wlr_log(WLR_ERROR, "Failed to create backend");
//         return false;
//     }

//     /* Core globals */
//     s->compositor = wlr_compositor_create(s->display, 5, s->renderer);
//     if (!s->compositor) {
//         wlr_log(WLR_ERROR, "Failed to create compositor");
//         return false;
//     }

//     wlr_subcompositor_create(s->display);
//     wlr_data_device_manager_create(s->display);

//     /* wl_shm — UNE SEULE FOIS */
//     wlr_shm_create_with_renderer(s->display, 1, s->renderer);

//     /* Seat */
//     s->seat = wlr_seat_create(s->display, "seat0");
//     if (!s->seat) {
//         wlr_log(WLR_ERROR, "Failed to create seat");
//         return false;
//     }

//     wlr_seat_set_capabilities(
//         s->seat,
//         WL_SEAT_CAPABILITY_POINTER | WL_SEAT_CAPABILITY_KEYBOARD
//     );

//     /* XDG shell */
//     nonos_xdg_shell_init(s);

//     /* Output layout */
//     s->output_layout = wlr_output_layout_create();
//     if (!s->output_layout) {
//         wlr_log(WLR_ERROR, "Failed to create output layout");
//         return false;
//     }

//     /* Scene */
//     s->scene = wlr_scene_create();
//     if (!s->scene) {
//         wlr_log(WLR_ERROR, "Failed to create scene");
//         return false;
//     }

//     wlr_scene_attach_output_layout(s->scene, s->output_layout);

//     /* Renderer (AVANT backend_start) */
//     s->renderer = wlr_renderer_autocreate(s->backend);
//     if (!s->renderer) {
//         wlr_log(WLR_ERROR, "Failed to create renderer");
//         return false;
//     }


//     /* Allocator APRÈS backend_start */
//     s->allocator = wlr_allocator_autocreate(s->backend, s->renderer);
//     if (!s->allocator) {
//         wlr_log(WLR_ERROR, "Failed to create allocator");
//         return false;
//     }

//     /* 🔴 LISTENER AVANT backend_start */
//     nonos_output_init(s);

//     /* Wayland socket */
//     const char *socket = wl_display_add_socket_auto(s->display);
//     if (!socket) {
//         wlr_log(WLR_ERROR, "Failed to create Wayland socket");
//         return false;
//     }
//     setenv("WAYLAND_DISPLAY", socket, 1);

//     /* Démarrage backend → new_output sera capturé */
//     if (!wlr_backend_start(s->backend)) {
//         wlr_log(WLR_ERROR, "Failed to start backend");
//         return false;
//     }

//     wlr_log(WLR_INFO, "Nonos compositor running on %s", socket);
//     return true;
// }

void nonos_server_run(struct nonos_server *s) {
    wl_display_run(s->display);
}

void nonos_server_fini(struct nonos_server *s) {
    wl_display_destroy(s->display);
}

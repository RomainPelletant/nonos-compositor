#include <stdlib.h>
#include <wlr/types/wlr_xdg_shell.h>
#include <wlr/util/log.h>
#include "nonos/server.h"
#include "nonos/view.h"

static void handle_xdg_surface_map(struct wl_listener *listener, void *data) {
    struct nonos_view *view = wl_container_of(listener, view, map);
    wlr_log(WLR_INFO, "Mapped a window");
}

static void handle_xdg_surface_unmap(struct wl_listener *listener, void *data) {
    struct nonos_view *view = wl_container_of(listener, view, unmap);
    wlr_log(WLR_INFO, "Unmapped a window");
}

static void handle_xdg_surface_destroy(struct wl_listener *listener, void *data) {
    struct nonos_view *view = wl_container_of(listener, view, destroy);
    free(view);
}

static void handle_new_xdg_surface(struct wl_listener *listener, void *data) {
    struct nonos_server *server =
        wl_container_of(listener, server, new_xdg_surface);

    struct wlr_xdg_surface *xdg_surface = data;

    if (xdg_surface->role != WLR_XDG_SURFACE_ROLE_TOPLEVEL) {
        return;
    }

    struct nonos_view *view = calloc(1, sizeof(*view));
    view->xdg_surface = xdg_surface;

    view->map.notify = handle_xdg_surface_map;
    wl_signal_add(&xdg_surface->surface->events.map, &view->map);

    view->unmap.notify = handle_xdg_surface_unmap;
    wl_signal_add(&xdg_surface->surface->events.unmap, &view->unmap);

    view->destroy.notify = handle_xdg_surface_destroy;
    wl_signal_add(&xdg_surface->events.destroy, &view->destroy);

    wlr_log(WLR_INFO, "New toplevel window created");
}

void nonos_xdg_shell_init(struct nonos_server *server) {
    server->xdg_shell =
        wlr_xdg_shell_create(server->display, 1);

    server->new_xdg_surface.notify = handle_new_xdg_surface;
    wl_signal_add(&server->xdg_shell->events.new_surface,
                  &server->new_xdg_surface);
}
#include <stdlib.h>

#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_output_layout.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/util/log.h>

#include "nonos/server.h"
#include "nonos/output.h"

/* --------------------------------------------------------- */
/* Output frame handler                                      */
/* --------------------------------------------------------- */

static void handle_output_frame(struct wl_listener *listener, void *data) {
    struct nonos_output *output =
        wl_container_of(listener, output, frame);

    if (!output->scene_output) {
        return;
    }

    /* Laisse wlr_scene gérer le rendu */
    wlr_scene_output_commit(output->scene_output, NULL);
}

/* --------------------------------------------------------- */
/* Output destroy handler                                    */
/* --------------------------------------------------------- */

static void handle_output_destroy(struct wl_listener *listener, void *data) {
    struct nonos_output *output =
        wl_container_of(listener, output, destroy);

    wl_list_remove(&output->frame.link);
    wl_list_remove(&output->destroy.link);

    free(output);
}

/* --------------------------------------------------------- */
/* New output handler                                        */
/* --------------------------------------------------------- */

static void handle_new_output(struct wl_listener *listener, void *data) {
    struct nonos_server *server =
        wl_container_of(listener, server, new_output);

    struct wlr_output *wlr_output = data;

    wlr_log(WLR_INFO, "New output detected: %s", wlr_output->name);

    /* Init rendering for this output */
    if (!wlr_output_init_render(
            wlr_output,
            server->allocator,
            server->renderer)) {
        wlr_log(WLR_ERROR, "Failed to init render for output");
        return;
    }

    /* Enable output */
    wlr_output_enable(wlr_output, true);
    if (!wlr_output_commit(wlr_output)) {
        wlr_log(WLR_ERROR, "Failed to commit output");
        return;
    }

    /* Track output */
    struct nonos_output *output = calloc(1, sizeof(*output));
    output->server = server;
    output->wlr_output = wlr_output;

    /* Scene output — CRÉÉ AVANT tout frame */
    output->scene_output =
        wlr_scene_output_create(server->scene, wlr_output);

    if (!output->scene_output) {
        wlr_log(WLR_ERROR, "Failed to create scene output");
        free(output);
        return;
    }

    /* Layout */
    wlr_output_layout_add_auto(server->output_layout, wlr_output);

    /* Frame listener */
    output->frame.notify = handle_output_frame;
    wl_signal_add(&wlr_output->events.frame, &output->frame);

    /* Destroy listener */
    output->destroy.notify = handle_output_destroy;
    wl_signal_add(&wlr_output->events.destroy, &output->destroy);

    /* Kick first frame */
    wlr_output_schedule_frame(wlr_output);

    wlr_log(WLR_INFO, "Output enabled: %s", wlr_output->name);
}

/* --------------------------------------------------------- */
/* Public init                                               */
/* --------------------------------------------------------- */

void nonos_output_init(struct nonos_server *server) {
    server->new_output.notify = handle_new_output;
    wl_signal_add(&server->backend->events.new_output,
                  &server->new_output);
}
#include <wlr/util/log.h>
#include <wayland-server-core.h>
#include "nonos/server.h"

int main(int argc, char **argv) {
    wlr_log_init(WLR_DEBUG, NULL);

    struct nonos_server server;
    if (!nonos_server_init(&server)) {
        wlr_log(WLR_ERROR, "Failed to init Nonos compositor");
        return 1;
    }

    nonos_server_run(&server);
    nonos_server_fini(&server);
    return 0;
}

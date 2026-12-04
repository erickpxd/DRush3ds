#include "midp/midp.h"
#include "util/zip.h"
#include "vm/vm.h"
#include "nanojava_bridge.h"
#include "hud_layers.h"

static const char *last_error;

const char *nanojava_error(void)
{
    return last_error;
}

void nanojava_request_exit(void)
{
    vm.exit_requested = true;
}

bool nanojava_is_exiting(void)
{
    return vm.exit_requested;
}

int nanojava_run(const char *classlib_path, const char *game_path, void (*poll)(void))
{
    // This frame stays active while the VM runs and scans the native stack.
    int stack_base;
    heap_set_stack_base(&stack_base);
    last_error = NULL;

    Zip *classlib = zip_open_file(classlib_path);
    if (!classlib) {
        last_error = "Cannot open classlib.jar";
        return 1;
    }
    Zip *app = zip_open_file(game_path);
    if (!app) {
        zip_close(classlib);
        last_error = "Cannot open game.jar";
        return 1;
    }

    VMOptions opt = {.heap_size = 8u << 20, .stack_slots = 16384, .max_frames = 512};
    hud_layers_configure(game_path);
    vm_init(&opt);
    midp_init();
    res_set_system(classlib);
    res_add_app_zip(app);
    const char *args[] = {"-midlet", ""};
    int code = 1;
    if (vm_boot(args, 2)) {
        vm_poll_hook = poll;
        code = vm_run();
        if (vm.uncaught) code = 1;
        if (code) last_error = "MIDlet exited with a VM error";
    } else {
        last_error = "Nano Java boot failed";
    }
    vm_shutdown();
    midp_shutdown();
    return code;
}

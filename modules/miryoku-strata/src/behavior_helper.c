/*
 * &hlp: the key helper's keys (see helper.h). Each press goes to the helper
 * on the screen instead of the computer; HLP_TOGGLE turns the helper and its
 * layer on or off.
 */

#define DT_DRV_COMPAT zmk_behavior_miryoku_helper

#include <zephyr/device.h>
#include <drivers/behavior.h>
#include <zmk/behavior.h>

#include "screen_helper.h"

struct behavior_helper_config {
    uint8_t layer;
};

static int on_helper_pressed(struct zmk_behavior_binding *binding,
                             struct zmk_behavior_binding_event event) {
    const struct device *dev = zmk_behavior_get_binding(binding->behavior_dev);
    const struct behavior_helper_config *cfg = dev->config;
    sv_helper_key(binding->param1, cfg->layer);
    return ZMK_BEHAVIOR_OPAQUE;
}

static int on_helper_released(struct zmk_behavior_binding *binding,
                              struct zmk_behavior_binding_event event) {
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api behavior_helper_driver_api = {
    .binding_pressed = on_helper_pressed,
    .binding_released = on_helper_released,
};

#define HELPER_INST(n)                                                                             \
    static const struct behavior_helper_config behavior_helper_config_##n = {                      \
        .layer = DT_INST_PROP(n, layer),                                                           \
    };                                                                                             \
    BEHAVIOR_DT_INST_DEFINE(n, NULL, NULL, NULL, &behavior_helper_config_##n, POST_KERNEL,         \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &behavior_helper_driver_api);

DT_INST_FOREACH_STATUS_OKAY(HELPER_INST)

/* One-time removal of this ThinkPad's obsolete bond. Other peers are untouched. */
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/addr.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/settings/settings.h>
#include <zmk/ble.h>

LOG_MODULE_REGISTER(lily58_targeted_fix, LOG_LEVEL_INF);

static int read_marker(const char *key, size_t len, settings_read_cb read_cb,
                       void *cb_arg, void *param) {
    if (key != NULL && strcmp(key, "done") == 0) {
        uint8_t value = 0;
        if (len != sizeof(value) || read_cb(cb_arg, &value, sizeof(value)) != sizeof(value)) {
            return -EIO;
        }
        *(bool *)param = value == 1;
    }
    return 0;
}

struct match_data { const bt_addr_le_t *peer; bool found; };
static void find_bond(const struct bt_bond_info *info, void *user_data) {
    struct match_data *match = user_data;
    if (bt_addr_le_cmp(&info->addr, match->peer) == 0) {
        match->found = true;
    }
}

static void remove_thinkpad_bond(struct k_work *work) {
    ARG_UNUSED(work);
    bool done = false;
    int err = settings_load_subtree_direct("lily58hostfix", read_marker, &done);
    if (err || done) {
        LOG_WRN("LILY58_FIX marker load=%d done=%d; no changes", err, done);
        return;
    }
    bt_addr_le_t peer;
    err = bt_addr_le_from_str("A8:93:4A:DE:82:3C", "public", &peer);
    if (err) {
        LOG_ERR("LILY58_FIX invalid target address: %d", err);
        return;
    }
    /* Persist before removal: a reboot must never delete a newly created bond. */
    const uint8_t marker = 1;
    err = settings_save_one("lily58hostfix/done", &marker, sizeof(marker));
    if (err) {
        LOG_ERR("LILY58_FIX marker save failed: %d; no changes", err);
        return;
    }
    const int original = zmk_ble_active_profile_index();
    int cleared = 0;
    for (int i = 0; i < ZMK_BLE_PROFILE_COUNT; i++) {
        if (bt_addr_le_cmp(zmk_ble_profile_address(i), &peer) != 0) continue;
        err = zmk_ble_prof_select(i);
        if (err) {
            LOG_ERR("LILY58_FIX select profile %d failed: %d", i, err);
            continue;
        }
        zmk_ble_clear_bonds();
        cleared++;
    }
    err = zmk_ble_prof_select(original);
    if (err) LOG_ERR("LILY58_FIX restore profile failed: %d", err);
    struct match_data match = { .peer = &peer, .found = false };
    bt_foreach_bond(BT_ID_DEFAULT, find_bond, &match);
    if (match.found) {
        err = bt_unpair(BT_ID_DEFAULT, &peer);
        LOG_WRN("LILY58_FIX targeted unpair result=%d", err);
    }
    match.found = false;
    bt_foreach_bond(BT_ID_DEFAULT, find_bond, &match);
    LOG_WRN("LILY58_FIX profiles_cleared=%d target_bond_remaining=%d active_profile=%d",
            cleared, match.found, zmk_ble_active_profile_index());
}
K_WORK_DELAYABLE_DEFINE(thinkpad_bond_work, remove_thinkpad_bond);
static int schedule_thinkpad_fix(void) {
    return k_work_schedule(&thinkpad_bond_work, K_SECONDS(8)) < 0 ? -EIO : 0;
}
SYS_INIT(schedule_thinkpad_fix, APPLICATION, 99);

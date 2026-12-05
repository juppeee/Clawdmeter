#pragma once
#include <stdint.h>

enum ble_state_t {
    BLE_STATE_INIT,
    BLE_STATE_ADVERTISING,
    BLE_STATE_CONNECTED,
    BLE_STATE_DISCONNECTED,
};

void ble_init(void);
void ble_tick(void);
ble_state_t ble_get_state(void);
const char* ble_get_device_name(void);
const char* ble_get_mac_address(void);
void ble_clear_bonds(void);
bool ble_has_bonds(void);

// True while a central recently finished the security handshake WITHOUT
// bonding — the signature of a host that still holds a key this board no
// longer has. That host keeps listing the board as paired and keeps failing to
// connect, which from the board's side is indistinguishable from no host at
// all unless we say so. Clears on a successful bond, on ble_clear_bonds(), and
// on its own after a while.
bool ble_pairing_rejected(void);
bool ble_has_data(void);
const char* ble_get_data(void);
void ble_send_ack(void);
void ble_send_nack(void);
void ble_request_refresh(void);

void ble_set_battery_level(int pct);
// Power state reported in every ack ("chg": charging, "usb": cable in), so a
// host can show more than the percentage. Hosts that don't read acks never
// see it; the payload they send is unchanged.
void ble_set_power_state(bool charging, bool usb);

// BLE HID keyboard
void ble_keyboard_press(uint8_t key, uint8_t modifier);
void ble_keyboard_release(void);

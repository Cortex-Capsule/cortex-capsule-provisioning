#pragma once

#include <Arduino.h>
#include <stdint.h>

enum class CortexCapsuleProvResult : uint8_t {
    SUCCESS,
    RESET,
};

struct CortexCapsuleProvisioningBranding {
    const char* brand_name;
    const char* setup_title;
    const char* setup_subtitle;
    const char* ap_prefix;
    const char* docs_url;
    const char* default_device_id;
};

struct CortexCapsuleProvisioningNetwork {
    const char* api_host;
    uint16_t api_port;
    const char* api_pair_path;
    const char* ap_password;
    uint32_t wifi_timeout_ms;
};

struct CortexCapsuleProvisioningCallbacks {
    bool (*save_wifi)(const char* ssid, const char* pass);
    bool (*save_identity)(const char* device_id, const char* token);
    void (*clear_all)();
    void (*show_status)(const char* text);
};

CortexCapsuleProvResult cortex_capsule_provisioning_run(
    const CortexCapsuleProvisioningBranding& branding,
    const CortexCapsuleProvisioningNetwork& network,
    const CortexCapsuleProvisioningCallbacks& callbacks);
#include <Arduino.h>
#include <Preferences.h>

#include "CortexCapsuleProvisioning.h"

static Preferences prefs;

static bool save_wifi(const char* ssid, const char* pass) {
    prefs.begin("cc-prov", false);
    prefs.putString("wifi_ssid", ssid);
    prefs.putString("wifi_pass", pass);
    prefs.end();
    return true;
}

static bool save_identity(const char* device_id, const char* token) {
    prefs.begin("cc-prov", false);
    prefs.putString("device_id", device_id);
    prefs.putString("device_token", token);
    prefs.end();
    return true;
}

static void clear_all() {
    prefs.begin("cc-prov", false);
    prefs.clear();
    prefs.end();
}

static void show_status(const char* text) {
    Serial.printf("[STATUS] %s\n", text);
}

void setup() {
    Serial.begin(115200);
    delay(200);

    CortexCapsuleProvisioningBranding branding = {
        .brand_name = "Cortex Capsule",
        .setup_title = "Cortex Capsule",
        .setup_subtitle = "Conecte seu dispositivo a plataforma",
        .ap_prefix = "Cortex Capsule",
        .docs_url = "https://cortex-capsule-server.onrender.com/docs",
        .default_device_id = "device-001",
    };

    CortexCapsuleProvisioningNetwork network = {
        .api_host = "cortex-capsule-server.onrender.com",
        .api_port = 443,
        .api_pair_path = "/ccp/pair",
        .ap_password = "",
        .wifi_timeout_ms = 15000,
    };

    CortexCapsuleProvisioningCallbacks callbacks = {
        .save_wifi = save_wifi,
        .save_identity = save_identity,
        .clear_all = clear_all,
        .show_status = show_status,
    };

    cortex_capsule_provisioning_run(branding, network, callbacks);
}

void loop() {
}
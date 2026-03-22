#include "CortexCapsuleProvisioning.h"
#include "CortexCapsuleLogo.h"

#include <ArduinoJson.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

struct ProvisioningRuntime {
    const CortexCapsuleProvisioningBranding* branding;
    const CortexCapsuleProvisioningNetwork* network;
    const CortexCapsuleProvisioningCallbacks* callbacks;
    WebServer* server;
    CortexCapsuleProvResult result;
    bool done;
};

static ProvisioningRuntime* s_runtime = nullptr;

static void set_status(const char* text) {
    if (s_runtime && s_runtime->callbacks && s_runtime->callbacks->show_status) {
        s_runtime->callbacks->show_status(text);
    }
}

static void make_ap_name(char* out, size_t len) {
    uint64_t mac = ESP.getEfuseMac();
    snprintf(out, len, "%s-%04X", s_runtime->branding->ap_prefix, (uint16_t)(mac & 0xFFFF));
}

static String build_setup_html() {
    const auto& branding = *s_runtime->branding;

    String html;
    html.reserve(5000);
    html += F("<!DOCTYPE html><html lang='pt-BR'><head><meta charset='UTF-8'>");
    html += F("<meta name='viewport' content='width=device-width,initial-scale=1'>");
    html += F("<title>");
    html += branding.brand_name;
    html += F(" - Setup</title><style>");
    html += F("*{box-sizing:border-box;margin:0;padding:0}");
    html += F("body{font-family:system-ui,-apple-system,sans-serif;background:radial-gradient(circle at top,#4c0519 0,#111111 45%,#060606 100%);color:#f8fafc;display:flex;align-items:center;justify-content:center;min-height:100vh;padding:1rem}");
    html += F(".card{background:rgba(24,24,27,.94);border:1px solid rgba(239,68,68,.22);border-radius:20px;padding:2rem;width:100%;max-width:460px;box-shadow:0 18px 60px rgba(0,0,0,.5)}");
    html += F(".brand{display:flex;align-items:center;gap:1rem;margin-bottom:1.5rem}");
    html += F(".mark{width:72px;height:72px;border-radius:20px;object-fit:cover;box-shadow:0 14px 30px rgba(239,68,68,.22);border:1px solid rgba(239,68,68,.18)}");
    html += F("h1{font-size:1.55rem;line-height:1.1;color:#fecaca}");
    html += F("h1 span{display:block;font-size:.84rem;font-weight:500;color:#fca5a5;margin-top:.3rem}");
    html += F("label{display:block;font-size:.8rem;color:#fca5a5;margin:.95rem 0 .3rem}");
    html += F("input{width:100%;padding:.75rem .9rem;background:#18181b;border:1px solid #3f3f46;border-radius:10px;color:#fafafa;font-size:1rem}");
    html += F("input:focus{outline:none;border-color:#ef4444;box-shadow:0 0 0 3px rgba(239,68,68,.18)}");
    html += F(".hint{font-size:.72rem;color:#a1a1aa;margin-top:.3rem}");
    html += F(".hint a{color:#f87171;text-decoration:none}");
    html += F("button{margin-top:1.5rem;width:100%;padding:.9rem;background:linear-gradient(135deg,#ef4444,#b91c1c);color:#fff;border:none;border-radius:12px;font-size:1rem;font-weight:700;cursor:pointer}");
    html += F("button:active{transform:translateY(1px)}");
    html += F("#status{margin-top:1rem;text-align:center;font-size:.92rem;min-height:1.2rem}");
    html += F(".ok{color:#4ade80}.err{color:#f87171}.spin{color:#fca5a5}");
    html += F("</style></head><body><div class='card'><div class='brand'><img class='mark' src='/brand-logo.jpg' alt='Cortex Capsule logo'><h1>");
    html += branding.setup_title;
    html += F("<span>");
    html += branding.setup_subtitle;
    html += F("</span></h1></div><form id='f'>");
    html += F("<label>Rede WiFi (SSID)</label><input name='ssid' required maxlength='32' autocomplete='off' placeholder='Nome da sua rede'>");
    html += F("<label>Senha WiFi</label><input name='pass' type='password' maxlength='64' autocomplete='off' placeholder='Senha da rede'>");
    html += F("<label>Device ID</label><input name='device_id' value='");
    html += branding.default_device_id;
    html += F("' required maxlength='32' autocomplete='off'>");
    html += F("<p class='hint'>ID cadastrado na <a href='");
    html += branding.docs_url;
    html += F("' target='_blank'>plataforma Cortex Capsule</a></p>");
    html += F("<label>Pair Code</label><input name='pair_code' required maxlength='6' pattern='\\d{6}' inputmode='numeric' placeholder='6 digitos'>");
    html += F("<p class='hint'>Gere no painel da Cortex Capsule e cole aqui para vincular o dispositivo.</p>");
    html += F("<button type='submit'>Conectar dispositivo</button></form><div id='status'></div></div><script>");
    html += F("var f=document.getElementById('f');var st=document.getElementById('status');f.onsubmit=function(e){e.preventDefault();st.className='spin';st.textContent='Conectando ao WiFi e autenticando na Cortex Capsule...';var d=new URLSearchParams(new FormData(f));fetch('/setup',{method:'POST',body:d,headers:{'Content-Type':'application/x-www-form-urlencoded'}}).then(function(r){return r.json();}).then(function(j){if(j.ok){st.className='ok';st.textContent='✓ '+j.msg;}else{st.className='err';st.textContent='✗ '+j.msg;}}).catch(function(err){st.className='err';st.textContent='Erro: '+err;});};");
    html += F("</script></body></html>");
    return html;
}

static bool do_pair(const char* device_id, const char* pair_code, char* token_out, size_t token_len) {
    WiFiClientSecure client;
    client.setInsecure();
    client.setTimeout(20);
    client.setHandshakeTimeout(15);

    if (!client.connect(s_runtime->network->api_host, s_runtime->network->api_port)) {
        Serial.println("[PROV] TLS connect failed");
        return false;
    }

    char body[128];
    snprintf(body, sizeof(body), "{\"pair_code\":\"%s\",\"device_id\":\"%s\"}", pair_code, device_id);

    char req[512];
    snprintf(req, sizeof(req),
             "POST %s HTTP/1.0\r\n"
             "Host: %s\r\n"
             "Content-Type: application/json\r\n"
             "Content-Length: %u\r\n"
             "Connection: close\r\n\r\n",
             s_runtime->network->api_pair_path,
             s_runtime->network->api_host,
             (unsigned)strlen(body));

    client.write((const uint8_t*)req, strlen(req));
    client.write((const uint8_t*)body, strlen(body));

    uint32_t t0 = millis();
    while (!client.available() && millis() - t0 < 20000) {
        delay(50);
    }
    if (!client.available()) {
        client.stop();
        return false;
    }

    String status_line = client.readStringUntil('\n');
    int http_code = 0;
    if (status_line.startsWith("HTTP/1.")) {
        http_code = status_line.substring(9, 12).toInt();
    }

    while (client.connected()) {
        String line = client.readStringUntil('\n');
        line.trim();
        if (line.length() == 0) break;
    }

    String resp_body;
    while (client.available()) {
        resp_body += (char)client.read();
    }
    client.stop();

    Serial.printf("[PROV] pair response %d: %s\n", http_code, resp_body.c_str());
    if (http_code != 200) {
        return false;
    }

    JsonDocument doc;
    if (deserializeJson(doc, resp_body) != DeserializationError::Ok) {
        return false;
    }

    const char* tok = doc["device_token"];
    if (!tok || !tok[0]) {
        return false;
    }

    strlcpy(token_out, tok, token_len);
    return true;
}

static void handle_setup_post() {
    String ssid_s = s_runtime->server->arg("ssid");
    String pass_s = s_runtime->server->arg("pass");
    String device_id_s = s_runtime->server->arg("device_id");
    String pair_code_s = s_runtime->server->arg("pair_code");

    if (ssid_s.isEmpty() || device_id_s.isEmpty() || pair_code_s.isEmpty()) {
        s_runtime->server->send(400, "application/json", "{\"ok\":false,\"msg\":\"Preencha todos os campos obrigatorios.\"}");
        return;
    }
    if (pair_code_s.length() != 6) {
        s_runtime->server->send(400, "application/json", "{\"ok\":false,\"msg\":\"Pair code deve ter 6 digitos.\"}");
        return;
    }

    set_status("WiFi...");
    Serial.printf("[PROV] ssid=%s device_id=%s pair_code=%s\n", ssid_s.c_str(), device_id_s.c_str(), pair_code_s.c_str());

    if (s_runtime->callbacks->save_wifi) {
        s_runtime->callbacks->save_wifi(ssid_s.c_str(), pass_s.c_str());
    }

    WiFi.mode(WIFI_AP_STA);
    WiFi.begin(ssid_s.c_str(), pass_s.c_str());
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < s_runtime->network->wifi_timeout_ms) {
        delay(200);
        yield();
    }

    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[PROV] WiFi connect failed");
        set_status("WiFi fail");
        s_runtime->server->send(200, "application/json", "{\"ok\":false,\"msg\":\"Nao foi possivel conectar ao WiFi. Verifique SSID e senha.\"}");
        return;
    }

    set_status("autenticando...");

    char token[96] = {0};
    bool paired = do_pair(device_id_s.c_str(), pair_code_s.c_str(), token, sizeof(token));
    if (!paired) {
        Serial.println("[PROV] pair failed");
        set_status("pair fail");
        s_runtime->server->send(200, "application/json", "{\"ok\":false,\"msg\":\"Pair code invalido ou expirado. Gere um novo codigo na plataforma.\"}");
        return;
    }

    if (s_runtime->callbacks->save_identity) {
        s_runtime->callbacks->save_identity(device_id_s.c_str(), token);
    }

    set_status("OK! reiniciando");
    s_runtime->server->send(200, "application/json", "{\"ok\":true,\"msg\":\"Configurado com sucesso! O dispositivo vai reiniciar.\"}");
    delay(500);
    s_runtime->done = true;
    s_runtime->result = CortexCapsuleProvResult::SUCCESS;
}

static void handle_reset() {
    if (s_runtime->callbacks->clear_all) {
        s_runtime->callbacks->clear_all();
    }
    s_runtime->server->send(200, "application/json", "{\"ok\":true,\"msg\":\"Reset feito. Reiniciando.\"}");
    delay(300);
    s_runtime->done = true;
    s_runtime->result = CortexCapsuleProvResult::RESET;
}

CortexCapsuleProvResult cortex_capsule_provisioning_run(
    const CortexCapsuleProvisioningBranding& branding,
    const CortexCapsuleProvisioningNetwork& network,
    const CortexCapsuleProvisioningCallbacks& callbacks) {
    ProvisioningRuntime runtime = {
        .branding = &branding,
        .network = &network,
        .callbacks = &callbacks,
        .server = nullptr,
        .result = CortexCapsuleProvResult::SUCCESS,
        .done = false,
    };
    s_runtime = &runtime;

    char ap_name[40];
    make_ap_name(ap_name, sizeof(ap_name));
    Serial.printf("[PROV] starting AP: %s\n", ap_name);

    WiFi.mode(WIFI_AP);
    WiFi.softAP(ap_name, network.ap_password);
    delay(200);

    set_status(ap_name);

    WebServer server(80);
    runtime.server = &server;

    server.on("/", HTTP_GET, []() {
        String html = build_setup_html();
        s_runtime->server->send(200, "text/html", html);
    });
    server.on("/brand-logo.jpg", HTTP_GET, []() {
        s_runtime->server->send_P(200, "image/jpeg", (const char*)CORTEX_CAPSULE_LOGO_JPG, CORTEX_CAPSULE_LOGO_JPG_LEN);
    });
    server.on("/setup", HTTP_POST, handle_setup_post);
    server.on("/reset", HTTP_POST, handle_reset);
    server.onNotFound([]() {
        s_runtime->server->sendHeader("Location", "http://192.168.4.1/", true);
        s_runtime->server->send(302, "text/plain", "");
    });

    server.begin();
    Serial.println("[PROV] web server started — waiting for user...");

    while (!runtime.done) {
        server.handleClient();
        delay(2);
    }

    server.stop();
    WiFi.softAPdisconnect(true);
    s_runtime = nullptr;
    return runtime.result;
}
// CCXBot · portal cautivo de configuración (REQ-SIS-16, REQ-SIS-17, REQ-SIS-19, REQ-SIS-20)
// HTTP en el puerto 80 de la red de configuración: elegir la red WiFi, su contraseña y la zona horaria.
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "net.h"
#include "net_priv.h"
#include "settings.h"
#include "tz_db.h"

#define SCAN_MAX      20
#define BODY_MAX      512

typedef struct {
    char ssid[NET_SSID_MAX + 1];
    int8_t rssi;
    bool locked;
} scan_entry_t;

static const char *TAG = "portal";
static httpd_handle_t s_httpd;
static portMUX_TYPE s_scan_lock = portMUX_INITIALIZER_UNLOCKED;
static scan_entry_t s_scan[SCAN_MAX];
static int s_scan_count;
static bool s_scanning;

// Página del portal. Colores de la SPEC-002 (fondo negro, superficie navy-900, acento naranja).
// Textos en inglés (REQ-SIS-14).
static const char PAGE[] =
    "<!doctype html><html lang=en><head><meta charset=utf-8>"
    "<meta name=viewport content='width=device-width,initial-scale=1'><title>CCXBot setup</title><style>"
    "body{margin:0;background:#000;color:#fff;font:16px/1.45 system-ui,sans-serif}"
    "main{max-width:420px;margin:0 auto;padding:24px 18px}h1{font-size:24px;margin:0 0 4px}"
    "h1 b{color:#F28C28}p{color:#C9D3DE;margin:0 0 18px}"
    "label{display:block;margin:16px 0 6px;color:#C9D3DE;font-size:14px}"
    "select,input{width:100%;box-sizing:border-box;padding:12px;border-radius:10px;border:1px solid #2C5279;"
    "background:#15304D;color:#fff;font-size:16px}"
    "button{margin-top:22px;width:100%;padding:14px;border:0;border-radius:10px;background:#F28C28;color:#000;"
    "font-size:17px;font-weight:600}button.s{background:#15304D;color:#fff;margin-top:8px;padding:10px;font-size:14px}"
    ".row{display:flex;gap:8px;align-items:center;margin-top:8px;color:#C9D3DE;font-size:14px}"
    ".row input{width:auto}#msg{margin-top:16px;min-height:1.4em}.err{color:#F7B470}.ok{color:#fff}"
    "</style></head><body><main><h1><b>CCX</b>Bot setup</h1><p>Connect your CCXBot to a Wi-Fi network.</p>"
    "<label for=net>Wi-Fi network</label><select id=net></select>"
    "<button class=s type=button onclick='scan(1)'>Scan again</button>"
    "<div id=manual hidden><label for=ssid>Network name</label><input id=ssid maxlength=32></div>"
    "<label for=pass>Password</label><input id=pass type=password maxlength=64 autocomplete=current-password>"
    "<div class=row><input id=show type=checkbox onchange=\"pass.type=this.checked?'text':'password'\">"
    "<span>Show password</span></div>"
    "<label for=tz>Time zone</label><select id=tz></select>"
    "<button type=button onclick=save()>Save and connect</button><div id=msg></div></main><script>"
    "const $=i=>document.getElementById(i);"
    "function msg(t,c){$('msg').textContent=t;$('msg').className=c||''}"
    "async function scan(r){msg('Scanning...');try{const l=await(await fetch('/api/scan'+(r?'?refresh=1':''))).json();"
    "const s=$('net');s.innerHTML='';for(const n of l){const o=document.createElement('option');o.value=n.s;"
    "o.textContent=n.s+(n.l?' \\u{1F512}':'')+' ('+n.r+' dBm)';s.appendChild(o)}"
    "const o=document.createElement('option');o.value='';o.textContent='Other network...';s.appendChild(o);"
    "s.onchange=()=>{$('manual').hidden=s.value!==''};s.onchange();msg(l.length?'':'No networks found yet.')}"
    "catch(e){msg('Scan failed, try again.','err')}}"
    "async function tz(){const l=await(await fetch('/api/tz')).json();const i=await(await fetch('/api/info')).json();"
    "let d=i.tz;try{const b=Intl.DateTimeFormat().resolvedOptions().timeZone;if(l.includes(b))d=b}catch(e){}"
    "const s=$('tz');for(const n of l){const o=document.createElement('option');o.value=o.textContent=n;"
    "if(n===d)o.selected=true;s.appendChild(o)}}"
    "async function save(){const ssid=$('net').value||$('ssid').value;const b={ssid,pass:$('pass').value,tz:$('tz').value};"
    "if(!ssid){msg('Choose a network.','err');return}msg('Saving...');"
    "try{const r=await(await fetch('/api/save',{method:'POST',headers:{'Content-Type':'application/json'},"
    "body:JSON.stringify(b)})).json();if(r.ok)msg('Saved. CCXBot is restarting and will connect to '+ssid+'.','ok');"
    "else msg(r.error||'Could not save.','err')}catch(e){msg('Could not save, try again.','err')}}"
    "scan(0);tz();</script></body></html>";

static esp_err_t send_json(httpd_req_t *req, cJSON *root)
{
    char *txt = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!txt) {
        return httpd_resp_send_500(req);
    }
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    esp_err_t err = httpd_resp_sendstr(req, txt);
    free(txt);
    return err;
}

static esp_err_t page_get(httpd_req_t *req)
{
    net_setup_activity();
    httpd_resp_set_type(req, "text/html");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, PAGE, sizeof(PAGE) - 1);
}

static esp_err_t info_get(httpd_req_t *req)
{
    net_setup_activity();
    net_status_t st;
    net_status(&st);
    settings_t s = settings_get();
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "ap", st.ap_ssid);
    cJSON_AddStringToObject(root, "tz", s.tz_name);
    cJSON_AddStringToObject(root, "ssid", st.ssid);
    return send_json(req, root);
}

void net_portal_scan(bool force)
{
    portENTER_CRITICAL(&s_scan_lock);
    bool start = !s_scanning && (force || s_scan_count == 0);
    if (start) {
        s_scanning = true;
    }
    portEXIT_CRITICAL(&s_scan_lock);
    if (start && esp_wifi_scan_start(NULL, false) != ESP_OK) {
        s_scanning = false;
    }
}

void net_portal_scan_done(void)
{
    uint16_t n = 0;
    esp_wifi_scan_get_ap_num(&n);
    wifi_ap_record_t *recs = calloc(n ? n : 1, sizeof(*recs));
    if (!recs) {
        esp_wifi_clear_ap_list();
        s_scanning = false;
        return;
    }
    esp_wifi_scan_get_ap_records(&n, recs);
    // Estático: corre en la tarea de eventos del sistema, de pila pequeña (se desbordaba, 2026-12-06)
    static scan_entry_t tmp[SCAN_MAX];
    int cnt = 0;
    for (int i = 0; i < n; i++) {
        char ssid[NET_SSID_MAX + 1];
        net_get_field(ssid, recs[i].ssid, sizeof(recs[i].ssid));
        if (!ssid[0]) {
            continue;  // redes ocultas: se escriben a mano
        }
        int j;
        for (j = 0; j < cnt && strcmp(tmp[j].ssid, ssid) != 0; j++) {
        }
        if (j < cnt) {
            if (recs[i].rssi > tmp[j].rssi) {
                tmp[j].rssi = recs[i].rssi;
            }
            continue;
        }
        if (cnt == SCAN_MAX) {
            continue;
        }
        strcpy(tmp[cnt].ssid, ssid);
        tmp[cnt].rssi = recs[i].rssi;
        tmp[cnt].locked = recs[i].authmode != WIFI_AUTH_OPEN;
        cnt++;
    }
    free(recs);
    // la más fuerte primero (REQ-SIS-16)
    for (int a = 1; a < cnt; a++) {
        scan_entry_t e = tmp[a];
        int b = a;
        while (b > 0 && tmp[b - 1].rssi < e.rssi) {
            tmp[b] = tmp[b - 1];
            b--;
        }
        tmp[b] = e;
    }
    portENTER_CRITICAL(&s_scan_lock);
    memcpy(s_scan, tmp, sizeof(tmp));
    s_scan_count = cnt;
    s_scanning = false;
    portEXIT_CRITICAL(&s_scan_lock);
    ESP_LOGI(TAG, "scan: %d networks", cnt);
}

static esp_err_t scan_get(httpd_req_t *req)
{
    net_setup_activity();
    char q[16];
    bool refresh = httpd_req_get_url_query_str(req, q, sizeof(q)) == ESP_OK && strstr(q, "refresh=1");
    if (refresh || s_scan_count == 0) {
        net_portal_scan(true);
        for (int i = 0; i < 50 && s_scanning; i++) {  // hasta 5 s
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }
    scan_entry_t copy[SCAN_MAX];
    portENTER_CRITICAL(&s_scan_lock);
    int n = s_scan_count;
    memcpy(copy, s_scan, sizeof(copy));
    portEXIT_CRITICAL(&s_scan_lock);
    cJSON *arr = cJSON_CreateArray();
    for (int i = 0; i < n; i++) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "s", copy[i].ssid);
        cJSON_AddNumberToObject(o, "r", copy[i].rssi);
        cJSON_AddBoolToObject(o, "l", copy[i].locked);
        cJSON_AddItemToArray(arr, o);
    }
    return send_json(req, arr);
}

static esp_err_t tz_get(httpd_req_t *req)
{
    // REQ-SIS-16: lista mundial de zonas IANA, enviada por trozos para no reservar 10 KB de golpe.
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "max-age=3600");
    char buf[512];
    size_t len = 0;
    buf[len++] = '[';
    for (unsigned i = 0; i < tz_db_count; i++) {
        size_t need = strlen(tz_db[i].name) + 4;
        if (len + need >= sizeof(buf)) {
            if (httpd_resp_send_chunk(req, buf, len) != ESP_OK) {
                return ESP_FAIL;
            }
            len = 0;
        }
        len += snprintf(buf + len, sizeof(buf) - len, "%s\"%s\"", i ? "," : "", tz_db[i].name);
    }
    buf[len++] = ']';
    httpd_resp_send_chunk(req, buf, len);
    return httpd_resp_send_chunk(req, NULL, 0);
}

static esp_err_t save_reply(httpd_req_t *req, const char *error)
{
    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject(root, "ok", error == NULL);
    if (error) {
        cJSON_AddStringToObject(root, "error", error);
    }
    return send_json(req, root);
}

static esp_err_t save_post(httpd_req_t *req)
{
    net_setup_activity();
    if (req->content_len == 0 || req->content_len > BODY_MAX) {
        return save_reply(req, "Invalid request.");
    }
    char body[BODY_MAX + 1];
    int got = 0;
    while (got < (int)req->content_len) {
        int r = httpd_req_recv(req, body + got, req->content_len - got);
        if (r <= 0) {
            return ESP_FAIL;
        }
        got += r;
    }
    body[got] = '\0';
    cJSON *root = cJSON_Parse(body);
    memset(body, 0, sizeof(body));  // la contraseña no se queda en la pila
    if (!root) {
        return save_reply(req, "Invalid request.");
    }
    const char *ssid = cJSON_GetStringValue(cJSON_GetObjectItem(root, "ssid"));
    const char *pass = cJSON_GetStringValue(cJSON_GetObjectItem(root, "pass"));
    const char *tz = cJSON_GetStringValue(cJSON_GetObjectItem(root, "tz"));
    const char *error = NULL;
    const char *posix = tz ? tz_db_lookup(tz) : NULL;
    // REQ-SIS-20: validación antes de guardar nada.
    if (!ssid || !net_ssid_valid(ssid)) {
        error = "The network name must be 1 to 32 bytes.";
    } else if (!pass || !net_pass_valid(pass)) {
        error = "The password must be empty, 8 to 63 characters, or 64 hex digits.";
    } else if (!posix) {
        error = "Unknown time zone.";
    } else if (settings_set_tz(tz, posix) != ESP_OK || net_save_credentials(ssid, pass) != ESP_OK) {
        error = "Could not save, try again.";
    }
    cJSON_Delete(root);
    esp_err_t err = save_reply(req, error);
    if (!error) {
        net_restart_soon();
    }
    return err;
}

// Cualquier otra URL (comprobaciones de conectividad del móvil) se redirige al portal. iOS necesita un cuerpo.
static esp_err_t redirect_404(httpd_req_t *req, httpd_err_code_t code)
{
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", "http://192.168.4.1/");
    httpd_resp_set_type(req, "text/html");
    return httpd_resp_sendstr(req, "<a href='http://192.168.4.1/'>CCXBot setup</a>");
}

esp_err_t net_portal_start(void)
{
    if (s_httpd) {
        return ESP_OK;
    }
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.max_uri_handlers = 8;
    cfg.lru_purge_enable = true;
    cfg.stack_size = 8192;  // cJSON y la página
    esp_err_t err = httpd_start(&s_httpd, &cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "httpd_start: %s", esp_err_to_name(err));
        return err;
    }
    const httpd_uri_t uris[] = {
        {.uri = "/", .method = HTTP_GET, .handler = page_get},
        {.uri = "/api/info", .method = HTTP_GET, .handler = info_get},
        {.uri = "/api/scan", .method = HTTP_GET, .handler = scan_get},
        {.uri = "/api/tz", .method = HTTP_GET, .handler = tz_get},
        {.uri = "/api/save", .method = HTTP_POST, .handler = save_post},
    };
    for (size_t i = 0; i < sizeof(uris) / sizeof(uris[0]); i++) {
        httpd_register_uri_handler(s_httpd, &uris[i]);
    }
    httpd_register_err_handler(s_httpd, HTTPD_404_NOT_FOUND, redirect_404);
    return ESP_OK;
}

void net_portal_stop(void)
{
    if (s_httpd) {
        httpd_stop(s_httpd);
        s_httpd = NULL;
    }
}

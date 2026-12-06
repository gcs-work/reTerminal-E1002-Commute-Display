#include "wifi_portal.h"
#include <Preferences.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>

void loadAppConfig(AppConfig& cfg) {
    Preferences p;
    p.begin("e1002_cfg", true);
    String s = p.getString("ssid", "");
    String pw = p.getString("pass", "");
    String dist = p.getString("dist", "將軍澳");
    String loc = p.getString("loc", "N11");
    p.end();

    strlcpy(cfg.ssid, s.c_str(), sizeof(cfg.ssid));
    strlcpy(cfg.password, pw.c_str(), sizeof(cfg.password));
    strlcpy(cfg.district, dist.c_str(), sizeof(cfg.district));
    strlcpy(cfg.jtisLoc, loc.c_str(), sizeof(cfg.jtisLoc));
    cfg.configured = (strlen(cfg.ssid) > 0);
}

void saveAppConfig(const AppConfig& cfg) {
    Preferences p;
    p.begin("e1002_cfg", false);
    p.putString("ssid", cfg.ssid);
    p.putString("pass", cfg.password);
    p.putString("dist", cfg.district);
    p.putString("loc", cfg.jtisLoc);
    p.end();
}

static String htmlEscape(const String& s) {
    String out;
    out.reserve(s.length());
    for (size_t i = 0; i < s.length(); i++) {
        char c = s[i];
        if (c == '&') out += "&amp;";
        else if (c == '<') out += "&lt;";
        else if (c == '>') out += "&gt;";
        else if (c == '"') out += "&quot;";
        else out += c;
    }
    return out;
}

bool runWifiSetupPortal(AppConfig& cfg, uint32_t timeoutMs) {
    WiFi.mode(WIFI_AP_STA);
    WiFi.disconnect();
    delay(100);

    int n = WiFi.scanNetworks();
    String optionsHtml;
    for (int i = 0; i < n && i < 20; i++) {
        String ssid = WiFi.SSID(i);
        if (ssid.length() == 0) continue;
        String esc = htmlEscape(ssid);
        String sel = (ssid == cfg.ssid) ? " selected" : "";
        optionsHtml += "<option value=\"" + esc + "\"" + sel + ">" + esc + " (" + String(WiFi.RSSI(i)) + " dBm)</option>";
    }

    const IPAddress apIP(192, 168, 4, 1);
    WiFi.softAPConfig(apIP, apIP, IPAddress(255, 255, 255, 0));
    WiFi.softAP("E1002-Setup");
    delay(200);

    DNSServer dns;
    dns.start(53, "*", apIP);

    WebServer server(80);
    bool saved = false;

    auto sendForm = [&]() {
        String page = R"HTML(<!DOCTYPE html><html lang="zh-HK"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>reTerminal E1002 設定</title>
<style>
body{font-family:-apple-system,sans-serif;background:#f4f5f7;color:#111;margin:0;padding:20px}
.card{max-width:420px;margin:0 auto;background:#fff;border-radius:14px;padding:22px;box-shadow:0 2px 12px rgba(0,0,0,.08)}
h1{font-size:20px;margin:0 0 6px} p{color:#555;font-size:14px;margin:0 0 18px}
label{display:block;font-size:14px;font-weight:600;margin:14px 0 6px}
input,select{width:100%;box-sizing:border-box;padding:11px;border:1px solid #ccc;border-radius:8px;font-size:16px}
button{width:100%;margin-top:20px;padding:13px;border:0;border-radius:10px;background:#137a38;color:#fff;font-size:16px;font-weight:700}
</style></head><body><div class="card">
<h1>reTerminal E1002 設定</h1>
<p>連接家中 2.4GHz Wi-Fi 以自動獲取香港天文台及運輸署實時數據</p>
<form method="POST" action="/save">
<label>選擇 Wi-Fi 網絡</label>
<select id="net" onchange="document.getElementById('ssid').value=this.value">
<option value="">-- 選擇掃描到的網絡 --</option>)HTML";
        page += optionsHtml;
        page += R"HTML(</select>
<label>Wi-Fi 名稱 (SSID)</label>
<input id="ssid" name="ssid" required value=")HTML";
        page += htmlEscape(cfg.ssid);
        page += R"HTML(">
<label>Wi-Fi 密碼</label>
<input name="pass" type="password" placeholder="如無密碼可留空">
<label>天氣監測站</label>
<select name="dist">
<option value="將軍澳" )HTML";
        if (strcmp(cfg.district, "將軍澳") == 0) page += "selected";
        page += R"HTML(>將軍澳</option>
<option value="西貢" )HTML";
        if (strcmp(cfg.district, "西貢") == 0) page += "selected";
        page += R"HTML(>西貢</option>
<option value="觀塘" )HTML";
        if (strcmp(cfg.district, "觀塘") == 0) page += "selected";
        page += R"HTML(>觀塘</option>
<option value="香港天文台" )HTML";
        if (strcmp(cfg.district, "香港天文台") == 0) page += "selected";
        page += R"HTML(>香港天文台</option>
</select>
<label>運輸署行車時間起點 (將軍澳)</label>
<select name="loc">
<option value="N11" )HTML";
        if (strcmp(cfg.jtisLoc, "N11") == 0) page += "selected";
        page += R"HTML(>N11 寶邑路西行（調景嶺・含三條隧道）</option>
<option value="N13" )HTML";
        if (strcmp(cfg.jtisLoc, "N13") == 0) page += "selected";
        page += R"HTML(>N13 翠嶺路東行（調景嶺・含三條隧道）</option>
<option value="N08" )HTML";
        if (strcmp(cfg.jtisLoc, "N08") == 0) page += "selected";
        page += R"HTML(>N08 寶順路南行（頌明苑）</option>
</select>
<button type="submit">儲存並重新啟動</button>
</form></div></body></html>)HTML";
        server.send(200, "text/html; charset=utf-8", page);
    };

    server.on("/", HTTP_GET, sendForm);
    server.on("/generate_204", HTTP_GET, sendForm);
    server.on("/hotspot-detect.html", HTTP_GET, sendForm);
    server.onNotFound(sendForm);

    server.on("/save", HTTP_POST, [&]() {
        String s = server.arg("ssid");
        String pw = server.arg("pass");
        String dist = server.arg("dist");
        String loc = server.arg("loc");
        s.trim();
        if (s.length() > 0) {
            bool ssidChanged = (s != String(cfg.ssid));
            strlcpy(cfg.ssid, s.c_str(), sizeof(cfg.ssid));
            if (pw.length() > 0 || ssidChanged) {
                strlcpy(cfg.password, pw.c_str(), sizeof(cfg.password));
            }
            if (dist.length() > 0) strlcpy(cfg.district, dist.c_str(), sizeof(cfg.district));
            if (loc.length() > 0) strlcpy(cfg.jtisLoc, loc.c_str(), sizeof(cfg.jtisLoc));
            cfg.configured = true;
            saveAppConfig(cfg);
            saved = true;
        }
        server.send(200, "text/html; charset=utf-8",
            "<!DOCTYPE html><html><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'>"
            "<body style='font-family:-apple-system,sans-serif;text-align:center;padding:40px'>"
            "<h2>設定已儲存！</h2><p>裝置正在連接 Wi-Fi 並更新電子墨水畫面…</p></body></html>");
    });

    server.begin();
    uint32_t startMs = millis();
    while (!saved && (millis() - startMs < timeoutMs)) {
        dns.processNextRequest();
        server.handleClient();
        delay(5);
    }

    delay(800);
    server.stop();
    dns.stop();
    WiFi.softAPdisconnect(true);
    return saved;
}

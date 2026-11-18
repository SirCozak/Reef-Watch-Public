// Reef Watch – WireGuard VPN (see vpn.h), Lite and Pro.
// Uses the WireGuard implementation from ciniml/WireGuard-ESP32 (BSD-3-Clause, Kenta Ida / Daniel Hope),
// driven directly so the pre-shared key and keep-alive from the router's config are used.
#include "vpn.h"
#include "settings.h"
#include "eventlog.h"
#include <WiFi.h>
#include <time.h>
#include "mbedtls/base64.h"
#include "lwip/netif.h"
#include "lwip/ip_addr.h"
#include "lwip/netdb.h"
#include "lwip/dns.h"
#include "lwip/tcpip.h"
#include "lwip/ip.h"
extern "C" {
#include "wireguardif.h"
#include "wireguard-platform.h"
}

struct Conf { String priv, addr, dns, pub, psk, host; uint16_t port = 51820, keepalive = 25; };
static bool parse(const String& text, Conf& c, String& err) {
  c = Conf();
  int i = 0;
  while (i < (int)text.length()) {
    int e = text.indexOf('\n', i); if (e < 0) e = text.length();
    String l = text.substring(i, e); l.trim(); i = e + 1;
    int eq = l.indexOf('='); if (l.startsWith("#") || l.startsWith("[") || eq < 0) continue;
    String k = l.substring(0, eq); k.trim(); k.toLowerCase();
    String v = l.substring(eq + 1); v.trim();
    if (k == "privatekey") c.priv = v;
    else if (k == "address") { int cm = v.indexOf(','); c.addr = cm > 0 ? v.substring(0, cm) : v; int sl = c.addr.indexOf('/'); if (sl > 0) c.addr = c.addr.substring(0, sl); }
    else if (k == "dns") { int cm = v.indexOf(','); c.dns = cm > 0 ? v.substring(0, cm) : v; c.dns.trim(); }
    else if (k == "publickey") c.pub = v;
    else if (k == "presharedkey") c.psk = v;
    else if (k == "endpoint") { int co = v.lastIndexOf(':'); c.host = co > 0 ? v.substring(0, co) : v; if (co > 0) c.port = v.substring(co + 1).toInt(); c.host.replace("[", ""); c.host.replace("]", ""); }
    else if (k == "persistentkeepalive") c.keepalive = v.toInt();
  }
  IPAddress a;
  if (c.priv.length() != 44) { err = "PrivateKey missing or not a WireGuard key"; return false; }
  if (c.pub.length() != 44)  { err = "Peer PublicKey missing or not a WireGuard key"; return false; }
  if (c.psk.length() && c.psk.length() != 44) { err = "PresharedKey is not a WireGuard key"; return false; }
  if (!a.fromString(c.addr)) { err = "Address missing (e.g. 10.6.0.2/32)"; return false; }
  if (c.host.isEmpty() || !c.port) { err = "Endpoint missing (e.g. 81.2.3.4:51820)"; return false; }
  if (g_settings.vpnPort > 0) c.port = g_settings.vpnPort;   // port set on the settings page wins
  if (!c.keepalive) c.keepalive = 25;                // a tunnel behind an office NAT needs keep-alives
  return true;
}
bool vpnConfigValid(const String& conf, String& err) { Conf c; return parse(conf, c, err); }

static struct netif s_nif = {0};
static struct netif* s_wg = nullptr;
static struct netif* s_prevDefault = nullptr;
static uint8_t s_peer = WIREGUARDIF_INVALID_INDEX;
static Conf s_c;                                     // kept: the library keeps pointers to these strings
static uint8_t s_pskRaw[32];
static ip_addr_t s_prevDns;
static volatile int s_state = 0;                     // 0 off, 1 starting, 2 running, 3 failed
static String s_err;
static uint32_t s_failMs = 0;

static void stopTunnel() {
  if (!s_wg) { s_state = 0; return; }
  netif_set_default(s_prevDefault); s_prevDefault = nullptr;
  dns_setserver(0, &s_prevDns);
  wireguardif_disconnect(s_wg, s_peer);
  wireguardif_remove_peer(s_wg, s_peer); s_peer = WIREGUARDIF_INVALID_INDEX;
  wireguardif_shutdown(s_wg);
  netif_remove(s_wg); s_wg = nullptr;
  s_state = 0;
  evLog(EV_SYSTEM, "VPN", "disconnected");
}

static void startTask(void*) {
  Conf& c = s_c;
  // resolve the router's address over the local network first
  ip_addr_t ep = IPADDR4_INIT_BYTES(0, 0, 0, 0); bool ok = false;
  for (int t = 0; t < 5 && !ok; t++) {
    struct addrinfo* res = nullptr; struct addrinfo hint; memset(&hint, 0, sizeof hint);
    if (lwip_getaddrinfo(c.host.c_str(), nullptr, &hint, &res) == 0 && res) {
      struct in_addr a4 = ((struct sockaddr_in*)res->ai_addr)->sin_addr;
      inet_addr_to_ip4addr(ip_2_ip4(&ep), &a4); lwip_freeaddrinfo(res); ok = true;
    } else vTaskDelay(pdMS_TO_TICKS(2000));
  }
  if (!ok) { s_err = "can't find " + c.host; s_state = 3; s_failMs = millis(); vTaskDelete(nullptr); return; }

  IPAddress local; local.fromString(c.addr);
  ip_addr_t ip = IPADDR4_INIT(static_cast<uint32_t>(local));
  ip_addr_t mask = IPADDR4_INIT_BYTES(255, 255, 255, 255), gw = IPADDR4_INIT_BYTES(0, 0, 0, 0);
  struct wireguardif_init_data wg; wg.private_key = c.priv.c_str(); wg.listen_port = c.port; wg.bind_netif = nullptr;
  struct wireguardif_peer peer; wireguardif_peer_init(&peer);
  peer.public_key = c.pub.c_str();
  size_t olen = 0;
  peer.preshared_key = (c.psk.length() && mbedtls_base64_decode(s_pskRaw, 32, &olen, (const uint8_t*)c.psk.c_str(), c.psk.length()) == 0 && olen == 32) ? s_pskRaw : nullptr;
  peer.allowed_ip = IPADDR4_INIT_BYTES(0, 0, 0, 0); peer.allowed_mask = IPADDR4_INIT_BYTES(0, 0, 0, 0);   // everything goes home
  peer.endpoint_ip = ep; peer.endport_port = c.port; peer.keep_alive = c.keepalive;

  LOCK_TCPIP_CORE();
  s_wg = netif_add(&s_nif, ip_2_ip4(&ip), ip_2_ip4(&mask), ip_2_ip4(&gw), &wg, &wireguardif_init, &ip_input);
  if (s_wg) {
    netif_set_up(s_wg);
    wireguard_platform_init();
    wireguardif_add_peer(s_wg, &peer, &s_peer);
    if (s_peer != WIREGUARDIF_INVALID_INDEX) {
      wireguardif_connect(s_wg, s_peer);
      s_prevDefault = netif_default;
      netif_set_default(s_wg);                         // home network (and internet) through the tunnel
      s_prevDns = *dns_getserver(0);
      IPAddress d; if (c.dns.length() && d.fromString(c.dns)) { ip_addr_t dn = IPADDR4_INIT(static_cast<uint32_t>(d)); dns_setserver(0, &dn); }
    }
  }
  UNLOCK_TCPIP_CORE();
  if (!s_wg || s_peer == WIREGUARDIF_INVALID_INDEX) { s_err = "could not start the tunnel"; s_state = 3; s_failMs = millis(); }
  else { s_state = 2; Serial.printf("[vpn] tunnel to %s:%u started\n", c.host.c_str(), c.port); }
  vTaskDelete(nullptr);
}

static bool atHome() { return WiFi.isConnected() && WiFi.SSID() == g_settings.wifiSsid; }

bool vpnUp() {
  if (s_state != 2 || !s_wg) return false;
  ip_addr_t cur; u16_t port;
  return wireguardif_peer_is_up(s_wg, s_peer, &cur, &port) == ERR_OK;
}

void vpnTick() {
  static bool wasUp = false;
  bool want = g_settings.vpnOn && g_settings.vpnConf.length() && WiFi.isConnected() && !atHome();
  if (!want) { if (s_state == 2 || s_state == 3) { LOCK_TCPIP_CORE(); stopTunnel(); UNLOCK_TCPIP_CORE(); } s_state = s_state == 1 ? 1 : 0; wasUp = false; return; }
  if (time(nullptr) < 1700000000) return;            // the handshake needs the right time
  if (s_state == 3 && millis() - s_failMs < 60000) return;   // wait a minute after a failure, then retry
  if (s_state == 0 || s_state == 3) {
    String err;
    if (!parse(g_settings.vpnConf, s_c, err)) { s_err = err; s_state = 3; s_failMs = millis(); return; }
    s_state = 1; s_err = "";
    xTaskCreatePinnedToCore(startTask, "vpnstart", 6144, nullptr, 1, nullptr, 0);
    return;
  }
  bool up = vpnUp();
  if (up != wasUp) { evLog(EV_SYSTEM, "VPN", up ? "connected to home" : "lost the connection - retrying"); wasUp = up; }
}

String vpnStatus() {
  if (!g_settings.vpnOn || g_settings.vpnConf.isEmpty()) return "off";
  if (!WiFi.isConnected()) return "waiting for Wi-Fi";
  if (atHome()) return "on home Wi-Fi - not needed";
  if (s_state == 3) return "error: " + s_err;
  if (s_state == 1) return "connecting";
  return vpnUp() ? "connected" : "connecting";
}

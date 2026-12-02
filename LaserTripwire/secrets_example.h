// Copy this file to "secrets.h" (same folder) and fill in your own values.
// secrets.h is listed in .gitignore, so your Wi-Fi password never ends up on GitHub.

#define WIFI_SSID   "your-wifi-name"
#define WIFI_PASS   "your-wifi-password"

// ntfy topic: install the ntfy app on your phone and subscribe to exactly this name.
// Topics are public: anyone who knows the name can read your alerts, so make it long and random.
#define NTFY_TOPIC  "tripwire-change-me-7f3k9q2x"

// Your time zone as a POSIX TZ string, used for the time in the alert. Examples:
//   India "IST-5:30"   UK "GMT0BST,M3.5.0/1,M10.5.0"   US Eastern "EST5EDT,M3.2.0,M11.1.0"
//   Central Europe "CET-1CEST,M3.5.0,M10.5.0/3"     no daylight saving "UTC0"
#define TIMEZONE    "UTC0"

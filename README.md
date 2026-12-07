# spotify-keychain-display
Tiny Spotify "Now Playing" display for ESP32 + 1.8" ST7735 TFT. Shows album art, title, artist and a live progress bar, and themes itself with the album's colours.

# 🎧 Pocket Spotify – ESP32 Now Playing Display

A tiny Spotify "Now Playing" display built with an **ESP32** and a **1.8" ST7735 TFT (128x160)**.
It shows the album art, song title, artist, elapsed/total time and a live progress bar. The whole screen automatically takes on the colours of the album cover.

> Works on **ESP32-S3** and **ESP32-C3 SuperMini** (the board is detected automatically).

---

## ✨ Features

- Album art (300px image decoded to 75x75, sharp and clean)
- Background and progress bar colours generated from the album art
- Large bold title/artist text, long names scroll smoothly
- Elapsed / total time and Play / Pause icon
- Flicker-free text rendering
- Auto token refresh (runs forever once set up)

---

## 🧰 Hardware

| Part | Notes |
|---|---|
| ESP32-S3 **or** ESP32-C3 SuperMini | Any 2.4 GHz WiFi capable board |
| 1.8" TFT SPI display, ST7735, 128x160 | Version "v1.1" red PCB works |
| Optional: Li-ion battery + 5V boost converter | For a portable / keychain build |

### Wiring

| TFT pin | ESP32-S3 | ESP32-C3 SuperMini |
|---|---|---|
| VCC | 3V3 | 3V3 |
| GND | GND | GND |
| CS | GPIO10 | GPIO7 |
| RESET | GPIO8 | GPIO10 |
| A0 / DC | GPIO9 | GPIO3 |
| SDA (MOSI) | GPIO11 | GPIO6 |
| SCK | GPIO12 | GPIO4 |
| LED (backlight) | 3V3 | 3V3 |

---

## 📚 Software Setup

1. Install **Arduino IDE** and add the **ESP32 board package** (Espressif Systems).
2. Install these libraries from *Library Manager*:
   - `Adafruit GFX Library`
   - `Adafruit ST7735 and ST7789 Library`
   - `ArduinoJson` (**version 7**)
   - `TJpg_Decoder`
3. Board settings:
   - ESP32-S3: **ESP32S3 Dev Module**
   - ESP32-C3: **ESP32C3 Dev Module**
   - **USB CDC On Boot: Enabled** (so Serial Monitor works)

---

## 🔑 Getting Your Spotify Credentials (Step by Step)

You need three things: **Client ID**, **Client Secret** and a **Refresh Token**.

> ⚠️ **Spotify Premium is required.** Since 2026, Spotify's Web API in *Development Mode* only works if the account that owns the developer app has an active Premium subscription. With a Free account you will get **HTTP 403** errors.

### Step 1 – Create a Spotify Developer App (Client ID + Client Secret)

1. Go to <https://developer.spotify.com/dashboard> and log in with your Spotify account.
2. Click **Create app**.
3. Fill in:
   - **App name:** anything (e.g. `ESP32 Now Playing`)
   - **App description:** anything
   - **Redirect URI:** `http://127.0.0.1:8888/callback`  ← type it exactly, then click **Add**
   - **APIs used:** tick **Web API**
4. Accept the terms and click **Save**.
5. Open your app → **Settings**.
   - **Client ID** is shown at the top. Copy it.
   - Click **View client secret** and copy the **Client Secret**.

### Step 2 – Add yourself as a user

In Development Mode only users you add can use the app.

1. In your app → **Settings → User Management**.
2. Enter your **name** and the **email of the Spotify account you log in with**, then click **Add user**.

### Step 3 – Get the Refresh Token

The refresh token lets the ESP32 log in on its own, forever. You only do this once.

**3a. Authorize the app**

Open this link in your browser (replace `YOUR_CLIENT_ID`):

```
https://accounts.spotify.com/authorize?client_id=YOUR_CLIENT_ID&response_type=code&redirect_uri=http://127.0.0.1:8888/callback&scope=user-read-currently-playing%20user-read-playback-state
```

Click **Agree / Allow**.

**3b. Copy the code**

The browser will then show an error page ("can't connect"). **This is normal.**
Look at the address bar. It looks like:

```
http://127.0.0.1:8888/callback?code=AQDxxxxxxxxxxxxxxxxxxxxxxxx
```

Copy **only the part after `code=`** (up to `&` if there is one). Do not copy the `http://...` part.

**3c. Exchange the code for tokens**

Open a terminal and run the command below. Paste your own values and do it **quickly**, the code expires within a few minutes and can be used only once.

*Windows (PowerShell)* – must be `curl.exe`, not `curl`:

```
curl.exe -X POST https://accounts.spotify.com/api/token -u YOUR_CLIENT_ID:YOUR_CLIENT_SECRET -d grant_type=authorization_code -d code=PASTE_CODE_HERE -d redirect_uri=http://127.0.0.1:8888/callback
```

*macOS / Linux:*

```
curl -X POST https://accounts.spotify.com/api/token -u YOUR_CLIENT_ID:YOUR_CLIENT_SECRET -d grant_type=authorization_code -d code=PASTE_CODE_HERE -d redirect_uri=http://127.0.0.1:8888/callback
```

You will get a response like this:

```json
{"access_token":"BQA...","token_type":"Bearer","expires_in":3600,"refresh_token":"AQA...","scope":"..."}
```

Copy the long value after `"refresh_token":` (without the quotes). **That is your Refresh Token.**

> Use only the **refresh_token** in the code. Do **not** use the `access_token`, it expires in one hour.

**Common errors in this step**

| Error | Meaning / Fix |
|---|---|
| `Authorization code expired` | Too slow. Repeat Step 3a and paste the new code immediately. |
| `Invalid authorization code` | You pasted the whole URL or part of it. Paste only what comes after `code=`. |
| `invalid_client` | Client ID or Secret is wrong. |
| `Invalid redirect URI` | The URI in the dashboard and in the command must match exactly. |
| PowerShell says `parameter name 'u' is ambiguous` | Use `curl.exe` instead of `curl`. |

---

## 🚀 Upload and Run

1. Open `spotify_display_v3.ino`.
2. Fill in your details at the top of the file:

```cpp
const char* WIFI_SSID      = "YOUR_WIFI";
const char* WIFI_PASS      = "YOUR_WIFI_PASSWORD";
const char* CLIENT_ID      = "YOUR_SPOTIFY_CLIENT_ID";
const char* CLIENT_SECRET  = "YOUR_SPOTIFY_CLIENT_SECRET";
const char* REFRESH_TOKEN  = "YOUR_SPOTIFY_REFRESH_TOKEN";
```

3. Select your board and port, click **Upload**.
4. Play a song on Spotify (phone or PC, same account). Within ~4 seconds it appears on the display.

> 🔒 **Never commit your real WiFi password, Client Secret or Refresh Token to GitHub.** Keep the placeholders in the repository.

---

## 🛠️ Troubleshooting

| Problem | Fix |
|---|---|
| `API error: 403` | Account needs Spotify Premium, and must be added under **User Management** (Step 2). |
| `API error: 401` / `Token error: 400` | Wrong Client ID, Secret or Refresh Token. Copy again without spaces. |
| Display says "play a song" | Nothing is playing. Start a song in the Spotify app. |
| Album art colours look wrong | Set `#define SWAP_COLORS true` at the top of the code. |
| Display shifted / garbage on edges | In `setup()` replace `INITR_BLACKTAB` with `INITR_GREENTAB` or `INITR_REDTAB`. |
| Dots / noise on screen | Lower `tft.setSPISpeed(16000000)` to `8000000`. |
| Serial Monitor is empty | Enable **USB CDC On Boot**, baud 115200. |
| Album art fails (`malloc failed`) | Lower RAM boards: in `loadAlbumArt` pick the smallest image from the Spotify image list. |
| Song name shows "Now Playing" | The title is non-English (Hindi, Punjabi, etc.). The built-in font only supports English characters. |

---

## 🎮 Optional: Button Controls

A second version (`spotify_display_v4.ino`) adds two buttons for playback control:

| Action | Result |
|---|---|
| Left tap | Previous song |
| Right tap | Next song |
| Left hold | Volume down |
| Right hold | Volume up |
| Both buttons together | Play / Pause |

For this version, add `user-modify-playback-state` to the scope in Step 3a:

```
...&scope=user-read-currently-playing%20user-read-playback-state%20user-modify-playback-state
```

and generate a new refresh token. Buttons connect between a GPIO and GND (internal pull-ups are used): GPIO0 / GPIO1 on the ESP32-C3, GPIO4 / GPIO5 on the ESP32-S3.

---

## 📁 Repository Structure

```
├── spotify_display_v3.ino   # Display only
├── spotify_display_v4.ino   # Display + 2 button control (optional)
└── README.md
```

---

## 🙏 Credits

- [Adafruit GFX / ST7735](https://github.com/adafruit/Adafruit-ST7735-Library)
- [TJpg_Decoder](https://github.com/Bodmer/TJpg_Decoder)
- [ArduinoJson](https://arduinojson.org/)
- [Spotify Web API](https://developer.spotify.com/documentation/web-api)

## 📄 License

MIT. Feel free to use, modify and share. This project is not affiliated with Spotify.

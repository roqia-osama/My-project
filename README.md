# Electricity Consumption Calculator

**Tagline:** Smart Energy. Better Living.  
**Creator:** Roqia Osama Hassan Darwish — Intelligent Systems Engineer

A full-stack residential electricity consumption calculator powered by a **C++17 calculation, validation, SQLite, and authentication backend**, paired with a responsive bilingual (**English LTR / Arabic RTL**) React frontend.

---

## Project Structure

```text
├── src/
│   ├── core.hpp / core.cpp             # C++17 calculation engine, validation, tariff logic, smart tips
│   ├── authentication.hpp / .cpp       # PBKDF2-HMAC-SHA256, /dev/urandom 256-bit sessions, IP rate limiting
│   ├── sqlite_db.hpp                   # Parameterized SQLite3 data layer (libsqlite3.so.0)
│   ├── http_server.hpp                 # Multi-threaded C++17 HTTP/1.1 server + MP4 Range streaming
│   ├── json.hpp                        # RFC-8259 JSON parser & UTF-8 serializer
│   ├── main.cpp                        # C++ HTTP API entrypoint
│   ├── App.tsx, i18n.ts, types.ts      # Bilingual React frontend & RTL/LTR state
│   └── components/                     # HomeView, CalculatorView, ResultsView, Charts, CreatorPortalView
├── db/
│   ├── schema.sql                      # SQLite schema (catalog, countries, tariff_bands, creator_credentials)
│   └── seed.sql                        # 15 predefined appliances + verified tariffs (EG, SA, LY)
├── public/
│   └── assets/intro.mp4                # Public introductory MP4 video (mobile-compatible H.264/AAC)
├── private/
│   ├── technical.mp4                   # Protected creator-only technical project video (outside public/)
│   └── code.txt                        # Sanitized architecture overview
├── tests/
│   └── test.cpp                        # 32 automated C++ unit & security tests
├── scripts/
│   └── build_videos.mjs                # FFmpeg + Gemini TTS video build script
├── server.ts                           # Port 3000 Express/Vite gateway spawning & proxying to C++ backend
├── Makefile & CMakeLists.txt           # C++ build configurations
└── .env.example                        # Environment configuration template (no secrets)
```

---

## Verified Residential Tariffs (SQLite `db/seed.sql`)

- **Egypt (`EG`, `EGP`)**: EgyptERA 7-tier residential slab structure (`0.68` to `2.23 EGP/kWh`) with tier customer service fees (`1` to `40 EGP`), supporting both marginal and whole-consumption tier transitions (`0%` VAT on residential electricity).
- **Saudi Arabia (`SA`, `SAR`)**: Saudi Electricity Company (`SEC` / `WERA`) progressive residential blocks (`0.18 SAR/kWh` for `1–6,000 kWh`, `0.30 SAR/kWh` above `6,000 kWh`) + `15% VAT` (valid through Dec 31, 2026).
- **Libya (`LY`, `LYD`)**: General Electricity Company of Libya (`GECOL`) heavily subsidized residential baseline (`0.020 LYD/kWh`, `0%` VAT).
- **Custom Price Mode**: Users can always enter a custom currency, rate/kWh, VAT %, and fixed monthly fee, clearly labeled as a user-entered estimate.

---

## Building & Running Locally

### Prerequisites
- `g++` (C++17) and `make` (or `cmake`)
- `libsqlite3.so.0`
- Node.js `>= 20`

### 1. Build & Test the C++ Backend
```bash
make all
make test
```
Or with CMake:
```bash
cmake -B build && cmake --build build && ctest --test-dir build --output-on-failure
```

### 2. Run Full Application (C++ Backend + Frontend on Port 3000)
```bash
npm install
cp .env.example .env
# Optional: set CREATOR_SECRET_CODE in .env (or configure on first visit to Creator Portal)
npm run dev
```
Open `http://localhost:3000`.

### 3. Production Build & Start
```bash
npm run build
npm start
```
To run the standalone C++ server directly (serving `dist/`):
```bash
CPP_BACKEND_PORT=8080 ./build/ecc_server
```

---

## Security Design

1. **No Secrets in Frontend or Repository**: `CREATOR_SECRET_CODE` is read exclusively by the C++ backend from server environment variables (`process.env`). If unset, the Creator Portal presents a one-time first-run setup form that hashes the secret using **PBKDF2-HMAC-SHA256 (100,000 iterations + 16-byte CSPRNG salt)** and persists only the hash in `db/electricity.db`.
2. **CSPRNG Sessions & Cookies**: Sessions use 256-bit random tokens from `/dev/urandom`, stored per-visitor in a `std::mutex`-guarded map with 2-hour expiration (`HttpOnly; SameSite=None; Secure` over HTTPS).
3. **Brute-Force Rate Limiting**: 5 failed verification attempts from an IP lock out authentication for 15 minutes (`429 Too Many Requests` + `Retry-After`).
4. **Protected Private Video**: `private/technical.mp4` is stored outside `public/` and `dist/`. Both playback (`/api/private/video`) and download (`/api/private/video/download`) enforce server-side authentication and canonical path confinement.

---

## Online HTTPS Deployment (Cloud Run / AI Studio)

1. Set `CREATOR_SECRET_CODE` in your hosting platform's **Secrets / Environment Variables** panel before sharing publicly.
2. Build command: `npm run build` (compiles both `./build/ecc_server` and `dist/`).
3. Start command: `npm start` (runs `server.ts` on `PORT`, spawns `./build/ecc_server` on `127.0.0.1:8080`, and enforces `Secure` cookies behind the HTTPS reverse proxy).
4. In Google AI Studio, click **Publish / Deploy** to deploy the container to an HTTPS Cloud Run URL that you can share directly with family and testers.

-- Electricity Consumption Calculator — SQLite Schema
-- Preserves original tables (countries, tariffs, blocks, appliances) plus creator_credentials for PBKDF2 auth.

PRAGMA foreign_keys = ON;

CREATE TABLE IF NOT EXISTS countries (
    code TEXT PRIMARY KEY,
    en TEXT NOT NULL,
    ar TEXT NOT NULL,
    currency TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS tariffs (
    id TEXT PRIMARY KEY,
    country TEXT NOT NULL REFERENCES countries(code) ON DELETE CASCADE,
    effective TEXT NOT NULL,
    updated TEXT NOT NULL,
    source TEXT NOT NULL,
    vat REAL NOT NULL DEFAULT 0.0 CHECK (vat >= 0.0 AND vat <= 1.0),
    note_en TEXT NOT NULL,
    note_ar TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS blocks (
    tariff TEXT NOT NULL REFERENCES tariffs(id) ON DELETE CASCADE,
    max_kwh REAL NOT NULL CHECK (max_kwh >= 0),
    fee REAL NOT NULL DEFAULT 0.0 CHECK (fee >= 0),
    up_to REAL NOT NULL CHECK (up_to >= 0),
    rate REAL NOT NULL CHECK (rate >= 0)
);

CREATE TABLE IF NOT EXISTS appliances (
    en TEXT NOT NULL UNIQUE,
    ar TEXT NOT NULL,
    watts REAL NOT NULL CHECK (watts > 0)
);

-- Stores salted PBKDF2-HMAC-SHA256 creator credential hash if configured via first-run setup
-- (Overridden automatically whenever CREATOR_SECRET_CODE environment variable is set)
CREATE TABLE IF NOT EXISTS creator_credentials (
    id INTEGER PRIMARY KEY CHECK (id = 1),
    creator_name TEXT NOT NULL,
    salt_hex TEXT NOT NULL,
    secret_hash_hex TEXT NOT NULL,
    iterations INTEGER NOT NULL DEFAULT 100000,
    updated_at TEXT NOT NULL
);

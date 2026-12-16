#include "authentication.hpp"

#include <array>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace ecc {

namespace {

// Standard FIPS 180-4 SHA-256 implementation in C++17 (no external OpenSSL header dependency)
struct Sha256 {
    uint32_t state[8];
    uint64_t bitlen = 0;
    uint8_t data[64];
    size_t datalen = 0;

    static constexpr uint32_t K[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
    };

    static inline uint32_t rotr(uint32_t x, uint32_t n) { return (x >> n) | (x << (32 - n)); }

    void init() {
        datalen = 0;
        bitlen = 0;
        state[0] = 0x6a09e667;
        state[1] = 0xbb67ae85;
        state[2] = 0x3c6ef372;
        state[3] = 0xa54ff53a;
        state[4] = 0x510e527f;
        state[5] = 0x9b05688c;
        state[6] = 0x1f83d9ab;
        state[7] = 0x5be0cd19;
    }

    void transform() {
        uint32_t m[64];
        for (int i = 0, j = 0; i < 16; ++i, j += 4) {
            m[i] = (static_cast<uint32_t>(data[j]) << 24) |
                   (static_cast<uint32_t>(data[j + 1]) << 16) |
                   (static_cast<uint32_t>(data[j + 2]) << 8) |
                   static_cast<uint32_t>(data[j + 3]);
        }
        for (int i = 16; i < 64; ++i) {
            uint32_t s0 = rotr(m[i - 15], 7) ^ rotr(m[i - 15], 18) ^ (m[i - 15] >> 3);
            uint32_t s1 = rotr(m[i - 2], 17) ^ rotr(m[i - 2], 19) ^ (m[i - 2] >> 10);
            m[i] = m[i - 16] + s0 + m[i - 7] + s1;
        }
        uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
        uint32_t e = state[4], f = state[5], g = state[6], h = state[7];
        for (int i = 0; i < 64; ++i) {
            uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            uint32_t ch = (e & f) ^ ((~e) & g);
            uint32_t temp1 = h + S1 + ch + K[i] + m[i];
            uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            uint32_t temp2 = S0 + maj;
            h = g; g = f; f = e; e = d + temp1;
            d = c; c = b; b = a; a = temp1 + temp2;
        }
        state[0] += a; state[1] += b; state[2] += c; state[3] += d;
        state[4] += e; state[5] += f; state[6] += g; state[7] += h;
    }

    void update(const uint8_t* in, size_t len) {
        for (size_t i = 0; i < len; ++i) {
            data[datalen++] = in[i];
            if (datalen == 64) {
                transform();
                bitlen += 512;
                datalen = 0;
            }
        }
    }

    std::array<uint8_t, 32> final() {
        size_t i = datalen;
        if (datalen < 56) {
            data[i++] = 0x80;
            while (i < 56) data[i++] = 0x00;
        } else {
            data[i++] = 0x80;
            while (i < 64) data[i++] = 0x00;
            transform();
            std::memset(data, 0, 56);
        }
        bitlen += datalen * 8;
        for (int j = 0; j < 8; ++j) {
            data[63 - j] = static_cast<uint8_t>((bitlen >> (j * 8)) & 0xFF);
        }
        transform();
        std::array<uint8_t, 32> out{};
        for (int j = 0; j < 8; ++j) {
            out[j * 4 + 0] = static_cast<uint8_t>((state[j] >> 24) & 0xFF);
            out[j * 4 + 1] = static_cast<uint8_t>((state[j] >> 16) & 0xFF);
            out[j * 4 + 2] = static_cast<uint8_t>((state[j] >> 8) & 0xFF);
            out[j * 4 + 3] = static_cast<uint8_t>(state[j] & 0xFF);
        }
        return out;
    }
};

std::array<uint8_t, 32> sha256Bytes(const uint8_t* data, size_t len) {
    Sha256 ctx;
    ctx.init();
    ctx.update(data, len);
    return ctx.final();
}

std::array<uint8_t, 32> hmacSha256(const std::vector<uint8_t>& key, const uint8_t* msg, size_t msgLen) {
    std::array<uint8_t, 64> keyBlock{};
    if (key.size() > 64) {
        auto hashed = sha256Bytes(key.data(), key.size());
        std::memcpy(keyBlock.data(), hashed.data(), 32);
    } else if (!key.empty()) {
        std::memcpy(keyBlock.data(), key.data(), key.size());
    }

    std::array<uint8_t, 64> oKeyPad{};
    std::array<uint8_t, 64> iKeyPad{};
    for (size_t i = 0; i < 64; ++i) {
        oKeyPad[i] = keyBlock[i] ^ 0x5c;
        iKeyPad[i] = keyBlock[i] ^ 0x36;
    }

    Sha256 inner;
    inner.init();
    inner.update(iKeyPad.data(), 64);
    if (msgLen > 0) inner.update(msg, msgLen);
    auto innerHash = inner.final();

    Sha256 outer;
    outer.init();
    outer.update(oKeyPad.data(), 64);
    outer.update(innerHash.data(), 32);
    return outer.final();
}

std::vector<uint8_t> hexToBytes(const std::string& hex) {
    std::vector<uint8_t> bytes;
    if (hex.size() % 2 != 0) return bytes;
    bytes.reserve(hex.size() / 2);
    for (size_t i = 0; i < hex.size(); i += 2) {
        unsigned int val = 0;
        std::istringstream iss(hex.substr(i, 2));
        iss >> std::hex >> val;
        bytes.push_back(static_cast<uint8_t>(val & 0xFF));
    }
    return bytes;
}

std::string bytesToHex(const uint8_t* data, size_t len) {
    std::ostringstream oss;
    oss << std::hex << std::setfill('0');
    for (size_t i = 0; i < len; ++i) {
        oss << std::setw(2) << static_cast<unsigned int>(data[i]);
    }
    return oss.str();
}

std::string trimSecret(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) ++start;
    size_t end = s.size();
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) --end;
    return s.substr(start, end - start);
}

std::string envCreatorSecret() {
    const char* raw = std::getenv("CREATOR_SECRET_CODE");
    if (!raw) return "";
    return trimSecret(std::string(raw));
}

} // namespace

AuthManager::AuthManager(SqliteDb& db, int sessionTtlSeconds, int maxFailedAttempts, int rateWindowSeconds)
    : db_(db),
      sessionTtlSeconds_(sessionTtlSeconds),
      maxFailedAttempts_(maxFailedAttempts),
      rateWindowSeconds_(rateWindowSeconds) {}

std::string AuthManager::randomHexBytes(size_t numBytes) {
    std::vector<uint8_t> buf(numBytes, 0);
    std::ifstream urandom("/dev/urandom", std::ios::binary);
    if (urandom) {
        urandom.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(numBytes));
    }
    return bytesToHex(buf.data(), buf.size());
}

std::string AuthManager::pbkdf2Sha256Hex(const std::string& password, const std::string& saltHex, int iterations) {
    std::vector<uint8_t> pwdKey(password.begin(), password.end());
    std::vector<uint8_t> salt = hexToBytes(saltHex);
    salt.push_back(0);
    salt.push_back(0);
    salt.push_back(0);
    salt.push_back(1); // Block index 1 (big-endian)

    auto u = hmacSha256(pwdKey, salt.data(), salt.size());
    auto dk = u;
    for (int iter = 1; iter < iterations; ++iter) {
        u = hmacSha256(pwdKey, u.data(), u.size());
        for (size_t j = 0; j < 32; ++j) {
            dk[j] ^= u[j];
        }
    }
    return bytesToHex(dk.data(), dk.size());
}

bool AuthManager::constantTimeEqual(const std::string& a, const std::string& b) {
    size_t maxLen = std::max(a.size(), b.size());
    volatile unsigned char diff = static_cast<unsigned char>(a.size() ^ b.size());
    for (size_t i = 0; i < maxLen; ++i) {
        unsigned char ca = i < a.size() ? static_cast<unsigned char>(a[i]) : 0;
        unsigned char cb = i < b.size() ? static_cast<unsigned char>(b[i]) : 0;
        diff = static_cast<unsigned char>(diff | (ca ^ cb));
    }
    return diff == 0;
}

bool AuthManager::isEnvSecretConfigured() const {
    return !envCreatorSecret().empty();
}

bool AuthManager::needsFirstRunSetup() {
    if (isEnvSecretConfigured()) return false;
    return !db_.getCreatorCredential().has_value();
}

void AuthManager::pruneExpiredSessionsUnlocked(std::chrono::steady_clock::time_point now) {
    for (auto it = sessions_.begin(); it != sessions_.end();) {
        if (now >= it->second.expiresSteady) {
            it = sessions_.erase(it);
        } else {
            ++it;
        }
    }
}

int AuthManager::checkRateLimitUnlocked(const std::string& clientKey, std::chrono::steady_clock::time_point now) {
    auto it = rateLimits_.find(clientKey);
    if (it == rateLimits_.end()) return 0;
    if (now < it->second.lockedUntil) {
        auto secs = std::chrono::duration_cast<std::chrono::seconds>(it->second.lockedUntil - now).count();
        return static_cast<int>(std::max<int64_t>(1, secs));
    }
    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - it->second.windowStart).count();
    if (elapsed >= rateWindowSeconds_) {
        rateLimits_.erase(it);
    }
    return 0;
}

void AuthManager::recordFailureUnlocked(const std::string& clientKey, std::chrono::steady_clock::time_point now) {
    auto& rec = rateLimits_[clientKey];
    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - rec.windowStart).count();
    if (rec.failedCount == 0 || elapsed >= rateWindowSeconds_) {
        rec.failedCount = 1;
        rec.windowStart = now;
        rec.lockedUntil = std::chrono::steady_clock::time_point{};
        return;
    }
    rec.failedCount += 1;
    if (rec.failedCount >= maxFailedAttempts_) {
        rec.lockedUntil = now + std::chrono::seconds(rateWindowSeconds_);
    }
}

void AuthManager::clearFailuresUnlocked(const std::string& clientKey) {
    rateLimits_.erase(clientKey);
}

std::string AuthManager::createSessionUnlocked(int64_t& outExpiresEpoch) {
    std::string token = randomHexBytes(32); // 256-bit CSPRNG token
    auto nowSteady = std::chrono::steady_clock::now();
    auto nowSys = std::chrono::system_clock::now();
    outExpiresEpoch = std::chrono::duration_cast<std::chrono::seconds>(nowSys.time_since_epoch()).count() + sessionTtlSeconds_;

    Session s;
    s.sessionId = token;
    s.expiresSteady = nowSteady + std::chrono::seconds(sessionTtlSeconds_);
    s.expiresEpoch = outExpiresEpoch;
    sessions_[token] = s;
    return token;
}

AuthStatus AuthManager::checkSession(const std::string& sessionId) {
    AuthStatus status;
    status.envConfigured = isEnvSecretConfigured();
    status.needsSetup = needsFirstRunSetup();

    if (sessionId.empty()) return status;

    std::lock_guard<std::mutex> lock(mu_);
    auto now = std::chrono::steady_clock::now();
    pruneExpiredSessionsUnlocked(now);
    auto it = sessions_.find(sessionId);
    if (it != sessions_.end()) {
        status.authenticated = true;
        status.expiresAtEpoch = it->second.expiresEpoch;
    }
    return status;
}

bool AuthManager::isAuthenticated(const std::string& sessionId) {
    if (sessionId.empty()) return false;
    std::lock_guard<std::mutex> lock(mu_);
    auto now = std::chrono::steady_clock::now();
    pruneExpiredSessionsUnlocked(now);
    return sessions_.find(sessionId) != sessions_.end();
}

LoginAttemptResult AuthManager::setupFirstRunSecret(const std::string& secret, const std::string& clientIp) {
    LoginAttemptResult res;
    if (isEnvSecretConfigured() || db_.getCreatorCredential().has_value()) {
        res.httpStatus = 403;
        res.errorCode = "SETUP_LOCKED";
        res.messageEn = "Creator access is already configured. Please sign in with your creator secret code.";
        res.messageAr = "تم إعداد رمز المنشئ مسبقاً. يرجى تسجيل الدخول برمز المنشئ الخاص بك.";
        return res;
    }

    std::string cleaned = trimSecret(secret);
    if (cleaned.size() < 6 || cleaned.size() > 128) {
        res.httpStatus = 400;
        res.errorCode = "WEAK_SECRET";
        res.messageEn = "Creator secret code must be between 6 and 128 characters.";
        res.messageAr = "يجب أن يتكون رمز المنشئ السري من 6 إلى 128 حرفاً.";
        return res;
    }

    std::string saltHex = randomHexBytes(16);
    const int iterations = 100000;
    std::string hashHex = pbkdf2Sha256Hex(cleaned, saltHex, iterations);

    CreatorCredentialRecord rec;
    rec.creatorName = "Roqia Osama Hassan Darwish";
    rec.saltHex = saltHex;
    rec.secretHashHex = hashHex;
    rec.iterations = iterations;

    std::time_t tNow = std::time(nullptr);
    std::ostringstream ts;
    ts << tNow;

    if (!db_.claimCreatorCredentialOnce(rec, ts.str())) {
        res.httpStatus = 403;
        res.errorCode = "SETUP_LOCKED";
        res.messageEn = "Creator access was already initialized.";
        res.messageAr = "تم تفعيل رمز المنشئ مسبقاً.";
        return res;
    }

    std::lock_guard<std::mutex> lock(mu_);
    clearFailuresUnlocked(clientIp);
    int64_t expEpoch = 0;
    res.sessionId = createSessionUnlocked(expEpoch);
    res.expiresAtEpoch = expEpoch;
    res.success = true;
    res.httpStatus = 200;
    return res;
}

LoginAttemptResult AuthManager::login(const std::string& secret, const std::string& clientIp) {
    LoginAttemptResult res;
    std::string clientKey = clientIp.empty() ? "unknown" : clientIp;

    {
        std::lock_guard<std::mutex> lock(mu_);
        auto now = std::chrono::steady_clock::now();
        pruneExpiredSessionsUnlocked(now);
        int waitSec = checkRateLimitUnlocked(clientKey, now);
        if (waitSec > 0) {
            res.httpStatus = 429;
            res.retryAfterSeconds = waitSec;
            res.errorCode = "RATE_LIMITED";
            res.messageEn = "Too many failed verification attempts. Please try again in " + std::to_string(waitSec) + " seconds.";
            res.messageAr = "محاولات تحقق فاشلة كثيرة. يرجى المحاولة مرة أخرى بعد " + std::to_string(waitSec) + " ثانية.";
            return res;
        }
    }

    std::string cleaned = trimSecret(secret);
    if (cleaned.empty() || cleaned.size() > 128) {
        res.httpStatus = 400;
        res.errorCode = "INVALID_INPUT";
        res.messageEn = "Please enter the creator secret code.";
        res.messageAr = "يرجى إدخال رمز المنشئ السري.";
        return res;
    }

    bool verified = false;
    std::string envSecret = envCreatorSecret();
    if (!envSecret.empty()) {
        // Constant-time comparison of SHA-256 digests so length differences never leak timing
        std::string hInput = pbkdf2Sha256Hex(cleaned, "6563635f656e765f73616c74", 1000);
        std::string hEnv = pbkdf2Sha256Hex(envSecret, "6563635f656e765f73616c74", 1000);
        verified = constantTimeEqual(hInput, hEnv);
    } else {
        auto recOpt = db_.getCreatorCredential();
        if (!recOpt.has_value()) {
            res.httpStatus = 409;
            res.errorCode = "SETUP_REQUIRED";
            res.messageEn = "Creator secret code is not initialized yet. Please complete first-run setup.";
            res.messageAr = "لم يتم تعيين رمز المنشئ بعد. يرجى إكمال الإعداد الأولي.";
            return res;
        }
        std::string computed = pbkdf2Sha256Hex(cleaned, recOpt->saltHex, recOpt->iterations);
        verified = constantTimeEqual(computed, recOpt->secretHashHex);
    }

    std::lock_guard<std::mutex> lock(mu_);
    auto now = std::chrono::steady_clock::now();
    if (!verified) {
        recordFailureUnlocked(clientKey, now);
        int waitSec = checkRateLimitUnlocked(clientKey, now);
        if (waitSec > 0) {
            res.httpStatus = 429;
            res.retryAfterSeconds = waitSec;
            res.errorCode = "RATE_LIMITED";
            res.messageEn = "Too many failed attempts. Access temporarily locked for " + std::to_string(waitSec) + " seconds.";
            res.messageAr = "محاولات فاشلة متكررة. تم قفل التحقق مؤقتاً لمدة " + std::to_string(waitSec) + " ثانية.";
        } else {
            res.httpStatus = 401;
            res.errorCode = "INVALID_SECRET";
            res.messageEn = "Invalid creator secret code.";
            res.messageAr = "رمز المنشئ السري غير صحيح.";
        }
        return res;
    }

    clearFailuresUnlocked(clientKey);
    int64_t expEpoch = 0;
    res.sessionId = createSessionUnlocked(expEpoch);
    res.expiresAtEpoch = expEpoch;
    res.success = true;
    res.httpStatus = 200;
    return res;
}

void AuthManager::logout(const std::string& sessionId) {
    if (sessionId.empty()) return;
    std::lock_guard<std::mutex> lock(mu_);
    sessions_.erase(sessionId);
}

} // namespace ecc

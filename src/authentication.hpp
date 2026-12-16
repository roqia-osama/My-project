#pragma once

#include "sqlite_db.hpp"

#include <chrono>
#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace ecc {

struct AuthStatus {
    bool authenticated = false;
    bool needsSetup = false;
    bool envConfigured = false;
    std::string creatorName = "Roqia Osama Hassan Darwish";
    int64_t expiresAtEpoch = 0;
};

struct LoginAttemptResult {
    bool success = false;
    int httpStatus = 200;
    std::string sessionId;
    int64_t expiresAtEpoch = 0;
    int retryAfterSeconds = 0;
    std::string errorCode;
    std::string messageEn;
    std::string messageAr;
};

class AuthManager {
public:
    explicit AuthManager(SqliteDb& db, int sessionTtlSeconds = 7200, int maxFailedAttempts = 5, int rateWindowSeconds = 900);

    bool isEnvSecretConfigured() const;
    bool needsFirstRunSetup();

    AuthStatus checkSession(const std::string& sessionId);
    bool isAuthenticated(const std::string& sessionId);

    LoginAttemptResult setupFirstRunSecret(const std::string& secret, const std::string& clientIp);
    LoginAttemptResult login(const std::string& secret, const std::string& clientIp);
    void logout(const std::string& sessionId);

    // Cryptographic helpers (exposed for unit tests)
    static std::string randomHexBytes(size_t numBytes);
    static std::string pbkdf2Sha256Hex(const std::string& password, const std::string& saltHex, int iterations);
    static bool constantTimeEqual(const std::string& a, const std::string& b);

private:
    struct Session {
        std::string sessionId;
        std::chrono::steady_clock::time_point expiresSteady;
        int64_t expiresEpoch = 0;
    };

    struct RateRecord {
        int failedCount = 0;
        std::chrono::steady_clock::time_point windowStart;
        std::chrono::steady_clock::time_point lockedUntil;
    };

    SqliteDb& db_;
    int sessionTtlSeconds_;
    int maxFailedAttempts_;
    int rateWindowSeconds_;
    std::mutex mu_;
    std::unordered_map<std::string, Session> sessions_;
    std::unordered_map<std::string, RateRecord> rateLimits_;

    void pruneExpiredSessionsUnlocked(std::chrono::steady_clock::time_point now);
    int checkRateLimitUnlocked(const std::string& clientKey, std::chrono::steady_clock::time_point now);
    void recordFailureUnlocked(const std::string& clientKey, std::chrono::steady_clock::time_point now);
    void clearFailuresUnlocked(const std::string& clientKey);
    std::string createSessionUnlocked(int64_t& outExpiresEpoch);
};

} // namespace ecc

#pragma once

#include "core.hpp"

#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <dlfcn.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <mutex>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#ifdef __linux__
#include <unistd.h>
#endif

namespace ecc {

struct CreatorCredentialRecord {
    std::string creatorName;
    std::string saltHex;
    std::string secretHashHex;
    int iterations = 100000;
};

class SqliteDb {
public:
    SqliteDb() = default;
    ~SqliteDb() { close(); }

    SqliteDb(const SqliteDb&) = delete;
    SqliteDb& operator=(const SqliteDb&) = delete;

    bool open(const std::string& dbPath, std::string& errOut) {
        std::lock_guard<std::mutex> lock(mu_);
        dbPath_ = dbPath;
        if (!loadLibrary(errOut)) {
            // Graceful fallback when running in minimal containers without libsqlite3.so.0
            fallbackMode_ = true;
            std::cerr << "[db] Note: " << errOut
                      << " — using in-process SQL-file store.\n";
            loadFallbackCredentialFromDiskUnlocked();
            errOut.clear();
            return true;
        }
        fallbackMode_ = false;
        if (db_) closeUnlocked();
        int rc = api_.open(dbPath.c_str(), &db_);
        if (rc != 0) {
            errOut = db_ ? api_.errmsg(db_) : "sqlite3_open failed";
            closeUnlocked();
            return false;
        }
        execUnlocked("PRAGMA foreign_keys = ON;", errOut);
        return true;
    }

    bool executeSqlFile(const std::string& filePath, std::string& errOut) {
        std::ifstream ifs(filePath);
        if (!ifs) {
            errOut = "Cannot open SQL file: " + filePath;
            return false;
        }
        std::ostringstream ss;
        ss << ifs.rdbuf();
        std::lock_guard<std::mutex> lock(mu_);
        if (fallbackMode_) {
            return execFallbackSqlUnlocked(ss.str(), errOut);
        }
        return execUnlocked(ss.str(), errOut);
    }

    std::vector<ApplianceCatalogItem> listCatalogAppliances() {
        std::lock_guard<std::mutex> lock(mu_);
        if (fallbackMode_) {
            return fbAppliances_;
        }
        std::vector<ApplianceCatalogItem> result;
        const char* sql = "SELECT rowid, en, ar, watts FROM appliances ORDER BY rowid ASC;";
        sqlite3_stmt* stmt = nullptr;
        if (api_.prepare_v2(db_, sql, -1, &stmt, nullptr) != 0) return result;
        while (api_.step(stmt) == 100) {
            ApplianceCatalogItem item;
            item.id = api_.column_int(stmt, 0);
            item.en = colStr(stmt, 1);
            item.ar = colStr(stmt, 2);
            item.watts = api_.column_double(stmt, 3);
            result.push_back(std::move(item));
        }
        api_.finalize(stmt);
        return result;
    }

    std::vector<CountryInfo> listCountries() {
        std::lock_guard<std::mutex> lock(mu_);
        if (fallbackMode_) {
            return fbCountries_;
        }
        std::vector<CountryInfo> result;
        const char* sql = "SELECT code, en, ar, currency FROM countries ORDER BY rowid ASC;";
        sqlite3_stmt* stmt = nullptr;
        if (api_.prepare_v2(db_, sql, -1, &stmt, nullptr) != 0) return result;
        while (api_.step(stmt) == 100) {
            CountryInfo c;
            c.code = colStr(stmt, 0);
            c.en = colStr(stmt, 1);
            c.ar = colStr(stmt, 2);
            c.currency = colStr(stmt, 3);
            result.push_back(std::move(c));
        }
        api_.finalize(stmt);
        return result;
    }

    std::optional<CountryInfo> findCountry(const std::string& code) {
        std::lock_guard<std::mutex> lock(mu_);
        if (fallbackMode_) {
            for (const auto& c : fbCountries_) {
                if (c.code == code) return c;
            }
            return std::nullopt;
        }
        const char* sql = "SELECT code, en, ar, currency FROM countries WHERE code = ?1 LIMIT 1;";
        sqlite3_stmt* stmt = nullptr;
        if (api_.prepare_v2(db_, sql, -1, &stmt, nullptr) != 0) return std::nullopt;
        api_.bind_text(stmt, 1, code.c_str(), static_cast<int>(code.size()), SQLITE_TRANSIENT_VAL);
        std::optional<CountryInfo> found;
        if (api_.step(stmt) == 100) {
            CountryInfo c;
            c.code = colStr(stmt, 0);
            c.en = colStr(stmt, 1);
            c.ar = colStr(stmt, 2);
            c.currency = colStr(stmt, 3);
            found = std::move(c);
        }
        api_.finalize(stmt);
        return found;
    }

    // Matches original activeTariff(code): newest tariff of a country already in effect.
    std::optional<TariffRecord> activeTariff(const std::string& countryCode) {
        std::lock_guard<std::mutex> lock(mu_);
        if (fallbackMode_) {
            return loadFallbackActiveTariffUnlocked(countryCode);
        }
        return loadActiveTariffUnlocked(countryCode);
    }

    std::optional<CreatorCredentialRecord> getCreatorCredential() {
        std::lock_guard<std::mutex> lock(mu_);
        if (fallbackMode_) {
            return fbCredential_;
        }
        const char* sql =
            "SELECT creator_name, salt_hex, secret_hash_hex, iterations FROM creator_credentials WHERE id = 1 LIMIT 1;";
        sqlite3_stmt* stmt = nullptr;
        if (api_.prepare_v2(db_, sql, -1, &stmt, nullptr) != 0) return std::nullopt;
        std::optional<CreatorCredentialRecord> rec;
        if (api_.step(stmt) == 100) {
            CreatorCredentialRecord r;
            r.creatorName = colStr(stmt, 0);
            r.saltHex = colStr(stmt, 1);
            r.secretHashHex = colStr(stmt, 2);
            r.iterations = api_.column_int(stmt, 3);
            rec = std::move(r);
        }
        api_.finalize(stmt);
        return rec;
    }

    bool claimCreatorCredentialOnce(const CreatorCredentialRecord& rec, const std::string& updatedAt) {
        std::lock_guard<std::mutex> lock(mu_);
        if (fallbackMode_) {
            if (fbCredential_.has_value()) return false;
            fbCredential_ = rec;
            saveFallbackCredentialToDiskUnlocked(rec, updatedAt);
            return true;
        }
        const char* sql =
            "INSERT INTO creator_credentials (id, creator_name, salt_hex, secret_hash_hex, iterations, updated_at) "
            "VALUES (1, ?1, ?2, ?3, ?4, ?5) ON CONFLICT(id) DO NOTHING;";
        sqlite3_stmt* stmt = nullptr;
        if (api_.prepare_v2(db_, sql, -1, &stmt, nullptr) != 0) return false;
        api_.bind_text(stmt, 1, rec.creatorName.c_str(), static_cast<int>(rec.creatorName.size()), SQLITE_TRANSIENT_VAL);
        api_.bind_text(stmt, 2, rec.saltHex.c_str(), static_cast<int>(rec.saltHex.size()), SQLITE_TRANSIENT_VAL);
        api_.bind_text(stmt, 3, rec.secretHashHex.c_str(), static_cast<int>(rec.secretHashHex.size()), SQLITE_TRANSIENT_VAL);
        api_.bind_int(stmt, 4, rec.iterations);
        api_.bind_text(stmt, 5, updatedAt.c_str(), static_cast<int>(updatedAt.size()), SQLITE_TRANSIENT_VAL);
        int rc = api_.step(stmt);
        int changes = api_.changes(db_);
        api_.finalize(stmt);
        return rc == 101 && changes == 1;
    }

    void close() {
        std::lock_guard<std::mutex> lock(mu_);
        closeUnlocked();
    }

private:
    struct sqlite3;
    struct sqlite3_stmt;
    static constexpr intptr_t SQLITE_TRANSIENT_VAL = -1;

    struct SqliteApi {
        void* handle = nullptr;
        int (*open)(const char*, sqlite3**) = nullptr;
        int (*close)(sqlite3*) = nullptr;
        int (*exec)(sqlite3*, const char*, int (*)(void*, int, char**, char**), void*, char**) = nullptr;
        const char* (*errmsg)(sqlite3*) = nullptr;
        void (*free)(void*) = nullptr;
        int (*prepare_v2)(sqlite3*, const char*, int, sqlite3_stmt**, const char**) = nullptr;
        int (*step)(sqlite3_stmt*) = nullptr;
        int (*finalize)(sqlite3_stmt*) = nullptr;
        int (*bind_text)(sqlite3_stmt*, int, const char*, int, intptr_t) = nullptr;
        int (*bind_int)(sqlite3_stmt*, int, int) = nullptr;
        int (*column_int)(sqlite3_stmt*, int) = nullptr;
        double (*column_double)(sqlite3_stmt*, int) = nullptr;
        const unsigned char* (*column_text)(sqlite3_stmt*, int) = nullptr;
        int (*column_type)(sqlite3_stmt*, int) = nullptr;
        int (*changes)(sqlite3*) = nullptr;
    } api_;

    sqlite3* db_ = nullptr;
    std::mutex mu_;
    std::string dbPath_;
    bool fallbackMode_ = false;

    struct FallbackBlockRow {
        std::string tariff;
        double maxKwh = 0.0;
        double fee = 0.0;
        double upTo = 0.0;
        double rate = 0.0;
    };
    std::vector<CountryInfo> fbCountries_;
    std::vector<TariffRecord> fbTariffs_;
    std::vector<FallbackBlockRow> fbBlocks_;
    std::vector<ApplianceCatalogItem> fbAppliances_;
    std::optional<CreatorCredentialRecord> fbCredential_;

    static std::string executableDir() {
#ifdef __linux__
        char buf[4096];
        ssize_t n = ::readlink("/proc/self/exe", buf, sizeof(buf) - 1);
        if (n > 0) {
            buf[n] = '\0';
            std::filesystem::path p(buf);
            return p.parent_path().string();
        }
#endif
        return "";
    }

    bool loadLibrary(std::string& errOut) {
        if (api_.handle) return true;
        std::vector<std::string> candidates;
        std::string exeDir = executableDir();
        if (!exeDir.empty()) {
            candidates.push_back(exeDir + "/libsqlite3.so.0");
            candidates.push_back(exeDir + "/libsqlite3.so");
        }
        candidates.push_back("./build/libsqlite3.so.0");
        candidates.push_back("build/libsqlite3.so.0");
        candidates.push_back("libsqlite3.so.0");
        candidates.push_back("/usr/lib/x86_64-linux-gnu/libsqlite3.so.0");
        candidates.push_back("/lib/x86_64-linux-gnu/libsqlite3.so.0");
        candidates.push_back("/usr/lib/aarch64-linux-gnu/libsqlite3.so.0");
        candidates.push_back("/lib/aarch64-linux-gnu/libsqlite3.so.0");
        candidates.push_back("libsqlite3.so");
        candidates.push_back("libsqlite3.dylib");

        for (const auto& path : candidates) {
            api_.handle = dlopen(path.c_str(), RTLD_LAZY);
            if (api_.handle) break;
        }
        if (!api_.handle) {
            errOut = "Failed to load libsqlite3 shared library via dlopen";
            return false;
        }
        auto loadSym = [&](auto& fn, const char* name) -> bool {
            fn = reinterpret_cast<std::decay_t<decltype(fn)>>(dlsym(api_.handle, name));
            return fn != nullptr;
        };
        if (!loadSym(api_.open, "sqlite3_open") ||
            !loadSym(api_.close, "sqlite3_close") ||
            !loadSym(api_.exec, "sqlite3_exec") ||
            !loadSym(api_.errmsg, "sqlite3_errmsg") ||
            !loadSym(api_.free, "sqlite3_free") ||
            !loadSym(api_.prepare_v2, "sqlite3_prepare_v2") ||
            !loadSym(api_.step, "sqlite3_step") ||
            !loadSym(api_.finalize, "sqlite3_finalize") ||
            !loadSym(api_.bind_text, "sqlite3_bind_text") ||
            !loadSym(api_.bind_int, "sqlite3_bind_int") ||
            !loadSym(api_.column_int, "sqlite3_column_int") ||
            !loadSym(api_.column_double, "sqlite3_column_double") ||
            !loadSym(api_.column_text, "sqlite3_column_text") ||
            !loadSym(api_.column_type, "sqlite3_column_type") ||
            !loadSym(api_.changes, "sqlite3_changes")) {
            errOut = "Missing required symbols in libsqlite3";
            return false;
        }
        return true;
    }

    void closeUnlocked() {
        if (db_) {
            api_.close(db_);
            db_ = nullptr;
        }
    }

    bool execUnlocked(const std::string& sql, std::string& errOut) {
        char* errmsg = nullptr;
        int rc = api_.exec(db_, sql.c_str(), nullptr, nullptr, &errmsg);
        if (rc != 0) {
            errOut = errmsg ? std::string(errmsg) : "sqlite3_exec failed";
            if (errmsg) api_.free(errmsg);
            return false;
        }
        return true;
    }

    std::string colStr(sqlite3_stmt* stmt, int col) {
        const unsigned char* txt = api_.column_text(stmt, col);
        return txt ? reinterpret_cast<const char*>(txt) : "";
    }

    std::optional<TariffRecord> loadActiveTariffUnlocked(const std::string& countryCode) {
        const char* sql =
            "SELECT id, country, effective, updated, source, vat, note_en, note_ar "
            "FROM tariffs WHERE country = ?1 AND effective <= date('now') "
            "ORDER BY effective DESC LIMIT 1;";
        sqlite3_stmt* stmt = nullptr;
        if (api_.prepare_v2(db_, sql, -1, &stmt, nullptr) != 0) return std::nullopt;
        api_.bind_text(stmt, 1, countryCode.c_str(), static_cast<int>(countryCode.size()), SQLITE_TRANSIENT_VAL);
        std::optional<TariffRecord> found;
        if (api_.step(stmt) == 100) {
            TariffRecord tr;
            tr.id = colStr(stmt, 0);
            tr.country = colStr(stmt, 1);
            tr.effective = colStr(stmt, 2);
            tr.updated = colStr(stmt, 3);
            tr.source = colStr(stmt, 4);
            tr.vat = api_.column_double(stmt, 5);
            tr.noteEn = colStr(stmt, 6);
            tr.noteAr = colStr(stmt, 7);
            tr.coreTariff.vat = tr.vat;
            tr.coreTariff.bands = loadBandsUnlocked(tr.id);
            found = std::move(tr);
        }
        api_.finalize(stmt);
        return found;
    }

    // Matches original loadTariff(): SELECT * FROM blocks WHERE tariff=? ORDER BY max_kwh, up_to
    std::vector<::Band> loadBandsUnlocked(const std::string& tariffId) {
        std::vector<::Band> bands;
        const char* sql =
            "SELECT max_kwh, fee, up_to, rate FROM blocks WHERE tariff = ?1 ORDER BY max_kwh ASC, up_to ASC;";
        sqlite3_stmt* stmt = nullptr;
        if (api_.prepare_v2(db_, sql, -1, &stmt, nullptr) != 0) return bands;
        api_.bind_text(stmt, 1, tariffId.c_str(), static_cast<int>(tariffId.size()), SQLITE_TRANSIENT_VAL);
        while (api_.step(stmt) == 100) {
            double maxKwh = api_.column_double(stmt, 0);
            double fee = api_.column_double(stmt, 1);
            double upTo = api_.column_double(stmt, 2);
            double rate = api_.column_double(stmt, 3);
            if (bands.empty() || bands.back().maxKwh != maxKwh) {
                bands.push_back({maxKwh, fee, {}});
            }
            bands.back().blocks.push_back({upTo, rate});
        }
        api_.finalize(stmt);
        return bands;
    }

    // =========================================================================
    // Fallback SQL-file store (used only if libsqlite3.so.0 is missing on host)
    // =========================================================================
    static std::string trimWs(const std::string& s) {
        size_t a = 0;
        while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
        size_t b = s.size();
        while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
        return s.substr(a, b - a);
    }

    static std::vector<std::string> splitSqlStatements(const std::string& sql) {
        std::vector<std::string> stmts;
        std::string cur;
        bool inStr = false;
        for (size_t i = 0; i < sql.size(); ++i) {
            char c = sql[i];
            if (!inStr && c == '-' && i + 1 < sql.size() && sql[i + 1] == '-') {
                while (i < sql.size() && sql[i] != '\n') ++i;
                continue;
            }
            if (c == '\'') {
                if (inStr && i + 1 < sql.size() && sql[i + 1] == '\'') {
                    cur += "''";
                    ++i;
                    continue;
                }
                inStr = !inStr;
            }
            if (!inStr && c == ';') {
                std::string t = trimWs(cur);
                if (!t.empty()) stmts.push_back(std::move(t));
                cur.clear();
            } else {
                cur += c;
            }
        }
        std::string t = trimWs(cur);
        if (!t.empty()) stmts.push_back(std::move(t));
        return stmts;
    }

    static std::vector<std::vector<std::string>> parseInsertTuples(const std::string& valuesPart) {
        std::vector<std::vector<std::string>> rows;
        size_t i = 0;
        while (i < valuesPart.size()) {
            while (i < valuesPart.size() && valuesPart[i] != '(') ++i;
            if (i >= valuesPart.size()) break;
            ++i; // skip '('
            std::vector<std::string> cols;
            while (i < valuesPart.size()) {
                while (i < valuesPart.size() && std::isspace(static_cast<unsigned char>(valuesPart[i]))) ++i;
                if (i >= valuesPart.size()) break;
                if (valuesPart[i] == '\'') {
                    ++i;
                    std::string val;
                    while (i < valuesPart.size()) {
                        if (valuesPart[i] == '\'' && i + 1 < valuesPart.size() && valuesPart[i + 1] == '\'') {
                            val += '\'';
                            i += 2;
                        } else if (valuesPart[i] == '\'') {
                            ++i;
                            break;
                        } else {
                            val += valuesPart[i++];
                        }
                    }
                    cols.push_back(std::move(val));
                } else {
                    std::string val;
                    while (i < valuesPart.size() && valuesPart[i] != ',' && valuesPart[i] != ')') {
                        val += valuesPart[i++];
                    }
                    cols.push_back(trimWs(val));
                }
                while (i < valuesPart.size() && std::isspace(static_cast<unsigned char>(valuesPart[i]))) ++i;
                if (i < valuesPart.size() && valuesPart[i] == ',') {
                    ++i;
                } else if (i < valuesPart.size() && valuesPart[i] == ')') {
                    ++i;
                    break;
                }
            }
            if (!cols.empty()) rows.push_back(std::move(cols));
        }
        return rows;
    }

    static double toDoubleSafe(const std::string& s) {
        try {
            return std::stod(s);
        } catch (...) {
            return 0.0;
        }
    }

    bool execFallbackSqlUnlocked(const std::string& sql, std::string&) {
        for (const auto& stmt : splitSqlStatements(sql)) {
            if (stmt.rfind("DELETE FROM blocks", 0) == 0) fbBlocks_.clear();
            else if (stmt.rfind("DELETE FROM tariffs", 0) == 0) fbTariffs_.clear();
            else if (stmt.rfind("DELETE FROM countries", 0) == 0) fbCountries_.clear();
            else if (stmt.rfind("DELETE FROM appliances", 0) == 0) fbAppliances_.clear();
            else if (stmt.rfind("INSERT INTO ", 0) == 0) {
                size_t valPos = stmt.find("VALUES");
                if (valPos == std::string::npos) continue;
                std::string header = trimWs(stmt.substr(12, valPos - 12));
                auto rows = parseInsertTuples(stmt.substr(valPos + 6));
                if (header.rfind("countries", 0) == 0) {
                    for (const auto& r : rows) {
                        if (r.size() >= 4) fbCountries_.push_back({r[0], r[1], r[2], r[3]});
                    }
                } else if (header.rfind("tariffs", 0) == 0) {
                    for (const auto& r : rows) {
                        if (r.size() >= 8) {
                            TariffRecord tr;
                            tr.id = r[0];
                            tr.country = r[1];
                            tr.effective = r[2];
                            tr.updated = r[3];
                            tr.source = r[4];
                            tr.vat = toDoubleSafe(r[5]);
                            tr.noteEn = r[6];
                            tr.noteAr = r[7];
                            tr.coreTariff.vat = tr.vat;
                            fbTariffs_.push_back(std::move(tr));
                        }
                    }
                } else if (header.rfind("blocks", 0) == 0) {
                    for (const auto& r : rows) {
                        if (r.size() >= 5) {
                            fbBlocks_.push_back({r[0], toDoubleSafe(r[1]), toDoubleSafe(r[2]), toDoubleSafe(r[3]), toDoubleSafe(r[4])});
                        }
                    }
                } else if (header.rfind("appliances", 0) == 0) {
                    for (const auto& r : rows) {
                        if (r.size() >= 3) {
                            int id = static_cast<int>(fbAppliances_.size() + 1);
                            fbAppliances_.push_back({id, r[0], r[1], toDoubleSafe(r[2])});
                        }
                    }
                }
            }
        }
        return true;
    }

    static std::string todayDateUtc() {
        std::time_t now = std::time(nullptr);
        std::tm tmUtc{};
#ifdef _WIN32
        gmtime_s(&tmUtc, &now);
#else
        gmtime_r(&now, &tmUtc);
#endif
        char buf[16];
        std::strftime(buf, sizeof(buf), "%Y-%m-%d", &tmUtc);
        return std::string(buf);
    }

    std::optional<TariffRecord> loadFallbackActiveTariffUnlocked(const std::string& countryCode) {
        std::string today = todayDateUtc();
        std::optional<TariffRecord> best;
        for (const auto& tr : fbTariffs_) {
            if (tr.country == countryCode && tr.effective <= today) {
                if (!best.has_value() || tr.effective > best->effective) {
                    best = tr;
                }
            }
        }
        if (!best.has_value()) return std::nullopt;

        std::vector<FallbackBlockRow> matching;
        for (const auto& b : fbBlocks_) {
            if (b.tariff == best->id) matching.push_back(b);
        }
        std::sort(matching.begin(), matching.end(), [](const FallbackBlockRow& a, const FallbackBlockRow& b) {
            if (a.maxKwh != b.maxKwh) return a.maxKwh < b.maxKwh;
            return a.upTo < b.upTo;
        });

        best->coreTariff.bands.clear();
        for (const auto& b : matching) {
            if (best->coreTariff.bands.empty() || best->coreTariff.bands.back().maxKwh != b.maxKwh) {
                best->coreTariff.bands.push_back({b.maxKwh, b.fee, {}});
            }
            best->coreTariff.bands.back().blocks.push_back({b.upTo, b.rate});
        }
        return best;
    }

    std::string fallbackCredentialPath() const {
        if (dbPath_.empty() || dbPath_ == ":memory:") return "";
        return dbPath_ + ".creator.dat";
    }

    void loadFallbackCredentialFromDiskUnlocked() {
        std::string p = fallbackCredentialPath();
        if (p.empty()) return;
        std::ifstream ifs(p);
        if (!ifs) return;
        CreatorCredentialRecord rec;
        std::string iterLine;
        if (std::getline(ifs, rec.creatorName) &&
            std::getline(ifs, rec.saltHex) &&
            std::getline(ifs, rec.secretHashHex) &&
            std::getline(ifs, iterLine)) {
            try {
                rec.iterations = std::stoi(iterLine);
                if (!rec.saltHex.empty() && !rec.secretHashHex.empty()) {
                    fbCredential_ = std::move(rec);
                }
            } catch (...) {}
        }
    }

    void saveFallbackCredentialToDiskUnlocked(const CreatorCredentialRecord& rec, const std::string& updatedAt) {
        std::string p = fallbackCredentialPath();
        if (p.empty()) return;
        std::ofstream ofs(p, std::ios::trunc);
        if (!ofs) return;
        ofs << rec.creatorName << "\n"
            << rec.saltHex << "\n"
            << rec.secretHashHex << "\n"
            << rec.iterations << "\n"
            << updatedAt << "\n";
    }
};

} // namespace ecc

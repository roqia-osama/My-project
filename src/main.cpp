#include "authentication.hpp"
#include "core.hpp"
#include "http_server.hpp"
#include "json.hpp"
#include "sqlite_db.hpp"

#include <climits>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#ifdef __linux__
#include <sys/prctl.h>
#endif

namespace fs = std::filesystem;

namespace {

ecc::http::Server* g_serverPtr = nullptr;

void handleSignal(int) {
    if (g_serverPtr) {
        g_serverPtr->stop();
    }
}

bool verifyCsrf(const ecc::http::Request& req) {
    std::string xrw = req.getHeader("x-requested-with");
    if (xrw == "XMLHttpRequest") return true;

    std::string origin = req.getHeader("origin");
    std::string host = req.getHeader("x-forwarded-host");
    if (host.empty()) host = req.getHeader("host");
    if (!origin.empty() && !host.empty()) {
        size_t schemePos = origin.find("://");
        std::string originHost = (schemePos == std::string::npos) ? origin : origin.substr(schemePos + 3);
        if (originHost == host) return true;
    }
    return false;
}

std::string buildSessionCookie(const std::string& sessionId, int maxAgeSeconds, bool isHttps) {
    std::ostringstream oss;
    oss << "ecc_session=" << sessionId
        << "; Path=/api; Max-Age=" << maxAgeSeconds
        << "; HttpOnly";
    if (isHttps) {
        oss << "; Secure; SameSite=None; Partitioned";
    } else {
        oss << "; SameSite=Lax";
    }
    return oss.str();
}

std::string resolveConfinedPath(const fs::path& baseDir, const fs::path& relativeTarget) {
    std::error_code ec;
    fs::path canonBase = fs::weakly_canonical(baseDir, ec);
    if (ec) return "";
    fs::path canonTarget = fs::weakly_canonical(baseDir / relativeTarget, ec);
    if (ec) return "";
    std::string baseStr = canonBase.string();
    std::string targetStr = canonTarget.string();
    if (!baseStr.empty() && baseStr.back() != '/') baseStr += '/';
    if (targetStr.rfind(baseStr, 0) != 0) return "";
    return targetStr;
}

std::string slugifyEn(const std::string& en) {
    std::string s;
    for (unsigned char c : en) {
        if (std::isalnum(c)) s += static_cast<char>(std::tolower(c));
        else if (c == ' ' || c == '-') s += '-';
    }
    return s;
}

ecc::json::Value serializeCountryTariff(const ecc::CountryInfo& c, const std::optional<ecc::TariffRecord>& trOpt) {
    using ecc::json::Value;
    Value obj = Value::makeObject();
    obj.objVal["countryCode"] = Value::makeString(c.code);
    obj.objVal["countryNameEn"] = Value::makeString(c.en);
    obj.objVal["countryNameAr"] = Value::makeString(c.ar);
    obj.objVal["currencyCode"] = Value::makeString(c.currency);
    obj.objVal["hasVerifiedTariff"] = Value::makeBool(trOpt.has_value());

    if (trOpt.has_value()) {
        const auto& tr = *trOpt;
        obj.objVal["tariffId"] = Value::makeString(tr.id);
        obj.objVal["vatRate"] = Value::makeNumber(tr.vat);
        obj.objVal["effectiveDate"] = Value::makeString(tr.effective);
        obj.objVal["updatedDate"] = Value::makeString(tr.updated);
        obj.objVal["source"] = Value::makeString(tr.source);
        obj.objVal["noteEn"] = Value::makeString(tr.noteEn);
        obj.objVal["noteAr"] = Value::makeString(tr.noteAr);

        Value bands = Value::makeArray();
        for (size_t i = 0; i < tr.coreTariff.bands.size(); ++i) {
            const auto& b = tr.coreTariff.bands[i];
            Value bo = Value::makeObject();
            bo.objVal["order"] = Value::makeInt(static_cast<int64_t>(i + 1));
            bo.objVal["maxKwh"] = b.maxKwh >= 1e11 ? Value::makeNull() : Value::makeNumber(b.maxKwh);
            bo.objVal["fee"] = Value::makeNumber(b.fee);

            Value blks = Value::makeArray();
            for (const auto& blk : b.blocks) {
                Value ko = Value::makeObject();
                ko.objVal["upTo"] = blk.upTo >= 1e11 ? Value::makeNull() : Value::makeNumber(blk.upTo);
                ko.objVal["rate"] = Value::makeNumber(blk.rate);
                blks.arrVal.push_back(std::move(ko));
            }
            bo.objVal["blocks"] = std::move(blks);
            bands.arrVal.push_back(std::move(bo));
        }
        obj.objVal["bands"] = std::move(bands);
    } else {
        obj.objVal["tariffId"] = Value::makeString("");
        obj.objVal["vatRate"] = Value::makeNumber(0.0);
        obj.objVal["effectiveDate"] = Value::makeString("");
        obj.objVal["updatedDate"] = Value::makeString("");
        obj.objVal["source"] = Value::makeString("");
        obj.objVal["noteEn"] = Value::makeString("No verified tariff. Enter your custom price per kWh.");
        obj.objVal["noteAr"] = Value::makeString("لا توجد تعريفة موثقة. أدخل سعر الكيلوواط ساعة المخصص.");
        obj.objVal["bands"] = Value::makeArray();
    }
    return obj;
}

ecc::json::Value serializeResults(const ecc::DetailedResults& res) {
    using ecc::json::Value;
    Value root = Value::makeObject();
    root.objVal["ok"] = Value::makeBool(res.ok);

    if (!res.ok) {
        Value errs = Value::makeArray();
        for (const auto& e : res.errors) {
            Value eo = Value::makeObject();
            eo.objVal["field"] = Value::makeString(e.field);
            eo.objVal["index"] = Value::makeInt(e.index);
            eo.objVal["code"] = Value::makeString(e.code);
            eo.objVal["messageEn"] = Value::makeString(e.messageEn);
            eo.objVal["messageAr"] = Value::makeString(e.messageAr);
            errs.arrVal.push_back(std::move(eo));
        }
        root.objVal["errors"] = std::move(errs);
        if (!res.errors.empty()) {
            root.objVal["error"] = Value::makeString(res.errors[0].code);
            if (res.errors[0].index >= 0) {
                root.objVal["index"] = Value::makeInt(res.errors[0].index);
            }
        }
        return root;
    }

    root.objVal["month"] = Value::makeInt(res.month);
    root.objVal["year"] = Value::makeInt(res.year);
    root.objVal["maxDaysInMonth"] = Value::makeInt(res.maxDaysInMonth);
    root.objVal["countryCode"] = Value::makeString(res.countryCode);
    root.objVal["countryNameEn"] = Value::makeString(res.countryNameEn);
    root.objVal["countryNameAr"] = Value::makeString(res.countryNameAr);
    root.objVal["currencyCode"] = Value::makeString(res.currencyCode);
    root.objVal["isCustomRate"] = Value::makeBool(res.isCustomRate);
    root.objVal["hasVerifiedTariff"] = Value::makeBool(res.hasVerifiedTariff);
    root.objVal["tariffId"] = Value::makeString(res.tariffId);
    root.objVal["effectiveDate"] = Value::makeString(res.effectiveDate);
    root.objVal["updatedDate"] = Value::makeString(res.updatedDate);
    root.objVal["source"] = Value::makeString(res.source);
    root.objVal["noteEn"] = Value::makeString(res.noteEn);
    root.objVal["noteAr"] = Value::makeString(res.noteAr);
    root.objVal["activeBandLabelEn"] = Value::makeString(res.activeBandLabelEn);
    root.objVal["activeBandLabelAr"] = Value::makeString(res.activeBandLabelAr);

    root.objVal["totalKwh"] = Value::makeNumber(res.totalKwh);
    root.objVal["energySubtotal"] = Value::makeNumber(res.energySubtotal);
    root.objVal["fixedServiceFee"] = Value::makeNumber(res.fixedServiceFee);
    root.objVal["vatAmount"] = Value::makeNumber(res.vatAmount);
    root.objVal["vatRate"] = Value::makeNumber(res.vatRate);
    root.objVal["totalBill"] = Value::makeNumber(res.totalBill);
    root.objVal["totalCost"] = Value::makeNumber(res.totalBill); // compatible alias

    root.objVal["hasHighestConsumer"] = Value::makeBool(res.hasHighestConsumer);
    root.objVal["highest"] = Value::makeInt(static_cast<int64_t>(res.highestIndex));
    root.objVal["highestApplianceName"] = Value::makeString(res.highestApplianceName);
    root.objVal["highestApplianceKwh"] = Value::makeNumber(res.highestApplianceKwh);
    root.objVal["highestApplianceShare"] = Value::makeNumber(res.highestApplianceShare);

    Value blocks = Value::makeArray();
    for (const auto& b : res.blocks) {
        Value bo = Value::makeObject();
        bo.objVal["labelEn"] = Value::makeString(b.labelEn);
        bo.objVal["labelAr"] = Value::makeString(b.labelAr);
        bo.objVal["kwh"] = Value::makeNumber(b.kwh);
        bo.objVal["ratePerKwh"] = Value::makeNumber(b.ratePerKwh);
        bo.objVal["cost"] = Value::makeNumber(b.cost);
        blocks.arrVal.push_back(std::move(bo));
    }
    root.objVal["blocks"] = std::move(blocks);

    Value lines = Value::makeArray();
    for (const auto& l : res.lines) {
        Value lo = Value::makeObject();
        lo.objVal["id"] = Value::makeString(l.id);
        lo.objVal["name"] = Value::makeString(l.name);
        lo.objVal["watts"] = Value::makeNumber(l.watts);
        lo.objVal["quantity"] = Value::makeInt(l.quantity);
        lo.objVal["hoursPerDay"] = Value::makeNumber(l.hoursPerDay);
        lo.objVal["daysPerMonth"] = Value::makeInt(l.daysPerMonth);
        lo.objVal["isCustom"] = Value::makeBool(l.isCustom);
        lo.objVal["monthlyKwh"] = Value::makeNumber(l.monthlyKwh);
        lo.objVal["sharePercent"] = Value::makeNumber(l.sharePercent);
        lo.objVal["estimatedCost"] = Value::makeNumber(l.estimatedCost);
        lines.arrVal.push_back(std::move(lo));
    }
    root.objVal["lines"] = std::move(lines);

    Value tips = Value::makeArray();
    for (const auto& t : res.tips) {
        Value to = Value::makeObject();
        to.objVal["category"] = Value::makeString(t.category);
        to.objVal["titleEn"] = Value::makeString(t.titleEn);
        to.objVal["titleAr"] = Value::makeString(t.titleAr);
        to.objVal["bodyEn"] = Value::makeString(t.bodyEn);
        to.objVal["bodyAr"] = Value::makeString(t.bodyAr);
        to.objVal["savingAmount"] = Value::makeNumber(t.savingAmount);
        tips.arrVal.push_back(std::move(to));
    }
    root.objVal["tips"] = std::move(tips);

    return root;
}

std::string mimeTypeForPath(const fs::path& p) {
    std::string ext = p.extension().string();
    if (ext == ".html") return "text/html; charset=utf-8";
    if (ext == ".js") return "application/javascript; charset=utf-8";
    if (ext == ".css") return "text/css; charset=utf-8";
    if (ext == ".json") return "application/json; charset=utf-8";
    if (ext == ".svg") return "image/svg+xml";
    if (ext == ".png") return "image/png";
    if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
    if (ext == ".mp4") return "video/mp4";
    return "application/octet-stream";
}

} // namespace

int main() {
    std::signal(SIGPIPE, SIG_IGN);
    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);
#ifdef __linux__
    ::prctl(PR_SET_PDEATHSIG, SIGTERM);
#endif

    fs::path rootDir = fs::current_path();
    fs::path dbDir = rootDir / "db";
    fs::path privateDir = rootDir / "private";
    fs::path distDir = fs::exists(rootDir / "dist") ? (rootDir / "dist") : (rootDir / "public");

    fs::create_directories(dbDir);
    std::string dbPath = (dbDir / "electricity.db").string();

    ecc::SqliteDb db;
    std::string err;
    if (!db.open(dbPath, err)) {
        std::cerr << "Database open error: " << err << std::endl;
        return 1;
    }
    if (!db.executeSqlFile((dbDir / "schema.sql").string(), err)) {
        std::cerr << "Schema init error: " << err << std::endl;
        return 1;
    }
    if (!db.executeSqlFile((dbDir / "seed.sql").string(), err)) {
        std::cerr << "Seed init error: " << err << std::endl;
        return 1;
    }

    ecc::AuthManager auth(db, 7200, 5, 900);
    ecc::http::Server server;
    g_serverPtr = &server;

    server.Get("/api/health", [](const ecc::http::Request&, ecc::http::Response& res) {
        using ecc::json::Value;
        Value v = Value::makeObject();
        v.objVal["ok"] = Value::makeBool(true);
        v.objVal["engine"] = Value::makeString("C++17");
        res.setJson(200, ecc::json::stringify(v));
    });

    server.Get("/api/catalog", [&db](const ecc::http::Request&, ecc::http::Response& res) {
        using ecc::json::Value;
        auto items = db.listCatalogAppliances();
        Value root = Value::makeObject();
        root.objVal["ok"] = Value::makeBool(true);
        Value arr = Value::makeArray();
        for (const auto& item : items) {
            Value o = Value::makeObject();
            o.objVal["id"] = Value::makeInt(item.id);
            o.objVal["slug"] = Value::makeString(slugifyEn(item.en));
            o.objVal["nameEn"] = Value::makeString(item.en);
            o.objVal["nameAr"] = Value::makeString(item.ar);
            o.objVal["defaultWatts"] = Value::makeNumber(item.watts);
            arr.arrVal.push_back(std::move(o));
        }
        root.objVal["appliances"] = std::move(arr);
        res.setJson(200, ecc::json::stringify(root));
    });

    server.Get("/api/tariffs", [&db](const ecc::http::Request&, ecc::http::Response& res) {
        using ecc::json::Value;
        auto countries = db.listCountries();
        Value root = Value::makeObject();
        root.objVal["ok"] = Value::makeBool(true);
        Value arr = Value::makeArray();
        for (const auto& c : countries) {
            auto tr = db.activeTariff(c.code);
            arr.arrVal.push_back(serializeCountryTariff(c, tr));
        }
        root.objVal["tariffs"] = std::move(arr);
        res.setJson(200, ecc::json::stringify(root));
    });

    // Original /api/data compatibility route
    server.Get("/api/data", [&db](const ecc::http::Request&, ecc::http::Response& res) {
        using ecc::json::Value;
        auto items = db.listCatalogAppliances();
        auto countries = db.listCountries();
        Value root = Value::makeObject();
        Value appArr = Value::makeArray();
        for (const auto& item : items) {
            Value o = Value::makeObject();
            o.objVal["en"] = Value::makeString(item.en);
            o.objVal["ar"] = Value::makeString(item.ar);
            o.objVal["watts"] = Value::makeNumber(item.watts);
            appArr.arrVal.push_back(std::move(o));
        }
        Value countryArr = Value::makeArray();
        for (const auto& c : countries) {
            Value co = Value::makeObject();
            co.objVal["code"] = Value::makeString(c.code);
            co.objVal["en"] = Value::makeString(c.en);
            co.objVal["ar"] = Value::makeString(c.ar);
            co.objVal["currency"] = Value::makeString(c.currency);
            auto tr = db.activeTariff(c.code);
            if (tr.has_value()) {
                Value to = Value::makeObject();
                to.objVal["id"] = Value::makeString(tr->id);
                to.objVal["country"] = Value::makeString(tr->country);
                to.objVal["effective"] = Value::makeString(tr->effective);
                to.objVal["updated"] = Value::makeString(tr->updated);
                to.objVal["source"] = Value::makeString(tr->source);
                to.objVal["vat"] = Value::makeNumber(tr->vat);
                to.objVal["note_en"] = Value::makeString(tr->noteEn);
                to.objVal["note_ar"] = Value::makeString(tr->noteAr);
                co.objVal["tariff"] = std::move(to);
            } else {
                co.objVal["tariff"] = Value::makeNull();
            }
            countryArr.arrVal.push_back(std::move(co));
        }
        root.objVal["appliances"] = std::move(appArr);
        root.objVal["countries"] = std::move(countryArr);
        res.setJson(200, ecc::json::stringify(root));
    });

    server.Post("/api/calculate", [&db](const ecc::http::Request& req, ecc::http::Response& res) {
        using ecc::json::Value;
        Value payload;
        try {
            payload = ecc::json::parse(req.body);
        } catch (const std::exception&) {
            res.setJson(400, "{\"ok\":false,\"error\":\"request\",\"errors\":[{\"field\":\"body\",\"index\":-1,\"code\":\"INVALID_JSON\",\"messageEn\":\"Invalid JSON request payload.\",\"messageAr\":\"صيغة بيانات الطلب غير صالحة.\"}]}");
            return;
        }
        if (!payload.isObject()) {
            res.setJson(400, "{\"ok\":false,\"error\":\"request\",\"errors\":[{\"field\":\"body\",\"index\":-1,\"code\":\"INVALID_JSON\",\"messageEn\":\"Request body must be a JSON object.\",\"messageAr\":\"يجب أن يكون محتوى الطلب كائن JSON.\"}]}");
            return;
        }

        ecc::CalculationRequest calcReq;
        // Support both React schema (countryCode/month/year/useCustomRate/customPricePerKwh/appliances)
        // and original C++ README schema (country/monthDays/customPrice/items)
        calcReq.countryCode = payload.getString("countryCode", payload.getString("country", ""));

        if (const Value* mdVal = payload.get("monthDays")) {
            calcReq.explicitMonthDays = (mdVal->isNumber() && mdVal->isInteger) ? static_cast<int>(mdVal->intVal) : -1;
        } else {
            const Value* mVal = payload.get("month");
            calcReq.month = (mVal && mVal->isNumber() && mVal->isInteger) ? static_cast<int>(mVal->intVal) : -1;
            const Value* yVal = payload.get("year");
            calcReq.year = (yVal && yVal->isNumber() && yVal->isInteger) ? static_cast<int>(yVal->intVal) : -1;
        }

        double legacyCustom = payload.getNumber("customPrice", 0.0);
        calcReq.useCustomRate = payload.getBool("useCustomRate", legacyCustom > 0.0);
        calcReq.customPricePerKwh = payload.get("customPricePerKwh") ? payload.getNumber("customPricePerKwh", 0.0) : legacyCustom;
        calcReq.customVatPercent = payload.getNumber("customVatPercent", 0.0);
        calcReq.customFixedFee = payload.getNumber("customFixedFee", 0.0);
        calcReq.customCurrencyCode = payload.getString("customCurrencyCode", "");

        const Value* appsVal = payload.get("appliances");
        if (!appsVal) appsVal = payload.get("items");

        if (appsVal && appsVal->isArray()) {
            for (const auto& item : appsVal->arrVal) {
                if (!item.isObject()) continue;
                ecc::RequestAppliance a;
                a.id = item.getString("id", "");
                a.name = item.getString("name", "");

                const Value* wVal = item.get("watts");
                a.watts = (wVal && wVal->isNumber()) ? wVal->numVal : -1.0;

                const Value* qVal = item.get("quantity");
                a.quantity = (qVal && qVal->isNumber()) ? qVal->numVal : 0.0;

                const Value* hVal = item.get("hoursPerDay");
                if (!hVal) hVal = item.get("hours");
                a.hoursPerDay = (hVal && hVal->isNumber()) ? hVal->numVal : -1.0;

                const Value* dVal = item.get("daysPerMonth");
                if (!dVal) dVal = item.get("days");
                a.daysPerMonth = (dVal && dVal->isNumber() && dVal->isInteger) ? static_cast<int>(dVal->intVal) : 0;

                a.isCustom = item.getBool("isCustom", false);
                calcReq.appliances.push_back(std::move(a));
            }
        }

        auto countryOpt = db.findCountry(calcReq.countryCode);
        auto tariffOpt = countryOpt.has_value() ? db.activeTariff(calcReq.countryCode) : std::nullopt;

        const ecc::CountryInfo* countryPtr = countryOpt.has_value() ? &countryOpt.value() : nullptr;
        const ecc::TariffRecord* tariffPtr = tariffOpt.has_value() ? &tariffOpt.value() : nullptr;

        ecc::DetailedResults result = ecc::calculateDetailed(calcReq, countryPtr, tariffPtr);
        res.setJson(result.ok ? 200 : 400, ecc::json::stringify(serializeResults(result)));
    });

    server.Get("/api/auth/status", [&auth](const ecc::http::Request& req, ecc::http::Response& res) {
        using ecc::json::Value;
        std::string sid = req.getCookie("ecc_session");
        ecc::AuthStatus st = auth.checkSession(sid);
        Value root = Value::makeObject();
        root.objVal["ok"] = Value::makeBool(true);
        root.objVal["authenticated"] = Value::makeBool(st.authenticated);
        root.objVal["needsSetup"] = Value::makeBool(st.needsSetup);
        root.objVal["creatorName"] = Value::makeString(st.creatorName);
        root.objVal["expiresAtEpoch"] = Value::makeInt(st.expiresAtEpoch);
        res.setJson(200, ecc::json::stringify(root));
    });

    server.Post("/api/auth/setup", [&auth](const ecc::http::Request& req, ecc::http::Response& res) {
        using ecc::json::Value;
        if (!verifyCsrf(req)) {
            res.setJson(403, "{\"ok\":false,\"errorCode\":\"CSRF_REJECTED\",\"messageEn\":\"Request origin verification failed.\",\"messageAr\":\"فشل التحقق من مصدر الطلب.\"}");
            return;
        }
        Value payload;
        try {
            payload = ecc::json::parse(req.body);
        } catch (...) {
            res.setJson(400, "{\"ok\":false,\"errorCode\":\"INVALID_JSON\",\"messageEn\":\"Invalid request payload.\",\"messageAr\":\"صيغة الطلب غير صالحة.\"}");
            return;
        }
        std::string secret = payload.getString("secretCode", "");
        auto result = auth.setupFirstRunSecret(secret, req.clientIp());
        if (!result.success) {
            Value errObj = Value::makeObject();
            errObj.objVal["ok"] = Value::makeBool(false);
            errObj.objVal["errorCode"] = Value::makeString(result.errorCode);
            errObj.objVal["messageEn"] = Value::makeString(result.messageEn);
            errObj.objVal["messageAr"] = Value::makeString(result.messageAr);
            res.setJson(result.httpStatus, ecc::json::stringify(errObj));
            return;
        }
        res.setCookies.push_back(buildSessionCookie(result.sessionId, 7200, req.isHttps()));
        Value okObj = Value::makeObject();
        okObj.objVal["ok"] = Value::makeBool(true);
        okObj.objVal["authenticated"] = Value::makeBool(true);
        okObj.objVal["expiresAtEpoch"] = Value::makeInt(result.expiresAtEpoch);
        res.setJson(200, ecc::json::stringify(okObj));
    });

    server.Post("/api/auth/login", [&auth](const ecc::http::Request& req, ecc::http::Response& res) {
        using ecc::json::Value;
        if (!verifyCsrf(req)) {
            res.setJson(403, "{\"ok\":false,\"errorCode\":\"CSRF_REJECTED\",\"messageEn\":\"Request origin verification failed.\",\"messageAr\":\"فشل التحقق من مصدر الطلب.\"}");
            return;
        }
        Value payload;
        try {
            payload = ecc::json::parse(req.body);
        } catch (...) {
            res.setJson(400, "{\"ok\":false,\"errorCode\":\"INVALID_JSON\",\"messageEn\":\"Invalid request payload.\",\"messageAr\":\"صيغة الطلب غير صالحة.\"}");
            return;
        }
        std::string secret = payload.getString("secretCode", "");
        auto result = auth.login(secret, req.clientIp());
        if (!result.success) {
            if (result.retryAfterSeconds > 0) {
                res.headers["Retry-After"] = std::to_string(result.retryAfterSeconds);
            }
            Value errObj = Value::makeObject();
            errObj.objVal["ok"] = Value::makeBool(false);
            errObj.objVal["errorCode"] = Value::makeString(result.errorCode);
            errObj.objVal["retryAfterSeconds"] = Value::makeInt(result.retryAfterSeconds);
            errObj.objVal["messageEn"] = Value::makeString(result.messageEn);
            errObj.objVal["messageAr"] = Value::makeString(result.messageAr);
            res.setJson(result.httpStatus, ecc::json::stringify(errObj));
            return;
        }
        res.setCookies.push_back(buildSessionCookie(result.sessionId, 7200, req.isHttps()));
        Value okObj = Value::makeObject();
        okObj.objVal["ok"] = Value::makeBool(true);
        okObj.objVal["authenticated"] = Value::makeBool(true);
        okObj.objVal["expiresAtEpoch"] = Value::makeInt(result.expiresAtEpoch);
        res.setJson(200, ecc::json::stringify(okObj));
    });

    server.Post("/api/auth/logout", [&auth](const ecc::http::Request& req, ecc::http::Response& res) {
        if (!verifyCsrf(req)) {
            res.setJson(403, "{\"ok\":false,\"errorCode\":\"CSRF_REJECTED\",\"messageEn\":\"Request origin verification failed.\",\"messageAr\":\"فشل التحقق من مصدر الطلب.\"}");
            return;
        }
        std::string sid = req.getCookie("ecc_session");
        auth.logout(sid);
        res.setCookies.push_back(buildSessionCookie("", 0, req.isHttps()));
        res.setJson(200, "{\"ok\":true,\"authenticated\":false}");
    });

    server.Get("/api/private/code-overview", [&auth, &privateDir](const ecc::http::Request& req, ecc::http::Response& res) {
        using ecc::json::Value;
        std::string sid = req.getCookie("ecc_session");
        if (!auth.isAuthenticated(sid)) {
            res.setJson(401, "{\"ok\":false,\"errorCode\":\"UNAUTHORIZED\",\"messageEn\":\"Creator authentication required.\",\"messageAr\":\"مطلوب التحقق من هوية المنشئ.\"}");
            return;
        }
        std::string safeNotesPath = resolveConfinedPath(privateDir, "code.txt");
        if (safeNotesPath.empty() || !fs::exists(safeNotesPath)) {
            res.setJson(404, "{\"ok\":false,\"errorCode\":\"NOT_FOUND\"}");
            return;
        }
        std::ifstream ifs(safeNotesPath);
        std::ostringstream ss;
        ss << ifs.rdbuf();
        Value root = Value::makeObject();
        root.objVal["ok"] = Value::makeBool(true);
        root.objVal["content"] = Value::makeString(ss.str());
        res.setJson(200, ecc::json::stringify(root));
    });

    server.setFallback([&distDir](const ecc::http::Request& req, ecc::http::Response& res) {
        if (req.path.rfind("/api/", 0) == 0 || req.path.rfind("/private", 0) == 0 || req.path.rfind("/db", 0) == 0) {
            res.setJson(404, "{\"ok\":false,\"error\":\"Not found\"}");
            return;
        }
        std::string rel = req.path == "/" ? "index.html" : req.path.substr(1);
        std::string resolved = resolveConfinedPath(distDir, rel);
        if (resolved.empty() || !fs::is_regular_file(resolved)) {
            resolved = resolveConfinedPath(distDir, "index.html");
            if (resolved.empty() || !fs::is_regular_file(resolved)) {
                res.setJson(404, "{\"ok\":false,\"error\":\"Not found\"}");
                return;
            }
        }
        ecc::http::Server::serveFileWithRange(req, res, resolved, mimeTypeForPath(resolved));
    });

    int port = 8081;
    if (const char* envPort = std::getenv("CPP_BACKEND_PORT")) {
        try { port = std::stoi(envPort); } catch (...) {}
    }

    int boundPort = port;
    if (!server.bindAndListen("127.0.0.1", port, boundPort)) {
        std::cerr << "Failed to bind C++ HTTP server on port " << port << std::endl;
        return 1;
    }

    std::cout << "Electricity Consumption Calculator C++17 Backend listening on http://127.0.0.1:" << boundPort << std::endl;
    server.runLoop();
    return 0;
}

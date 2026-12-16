#include "../src/authentication.hpp"
#include "../src/core.hpp"
#include "../src/json.hpp"
#include "../src/sqlite_db.hpp"

#include <cassert>
#include <cmath>
#include <iostream>
#include <thread>
#include <vector>

namespace {

int g_passed = 0;
int g_failed = 0;

void check(bool cond, const std::string& name) {
    if (cond) {
        ++g_passed;
        std::cout << "[PASS] " << name << "\n";
    } else {
        ++g_failed;
        std::cerr << "[FAIL] " << name << "\n";
    }
}

bool near(double a, double b, double eps = 0.01) {
    return std::fabs(a - b) <= eps;
}

} // namespace

int main() {
    std::cout << "=== Running Electricity Consumption Calculator C++ Unit & Integration Tests ===\n\n";

    // 1. Exact original tests from user's tests/test.cpp
    {
        ::Appliance ac{"AC", 1500, 2, 6, 25}, tv{"TV", 100, 1, 5, 30};
        check(near(::monthlyKwh(ac), 450), "Original test: monthlyKwh(AC 1500W*2*6h*25d) == 450");
        check(near(::monthlyKwh(tv), 15), "Original test: monthlyKwh(TV 100W*1*5h*30d) == 15");

        ::Tariff flat{{{1e12, 0, {{1e12, 2}}}}, 0};
        ::Results r = ::calculate({tv, ac}, flat);
        check(near(r.totalKwh, 465) && near(r.totalCost, 930) && r.highest == 1,
              "Original test: calculate({tv, ac}, flat) == 465 kWh, 930, highest=1");
        check(near(r.lines[0].cost + r.lines[1].cost, 930),
              "Original test: proportional appliance costs sum to total bill (930)");

        check(::validate(ac, 30).empty(), "Original test: valid appliance passes");
        check(::validate({"x", 0, 1, 1, 1}, 30) == "watts", "Original test: watts <= 0 rejected");
        check(::validate({"x", 1, 1.5, 1, 1}, 30) == "quantity", "Original test: fractional quantity rejected");
        check(::validate({"x", 1, 1, 25, 1}, 30) == "hours", "Original test: hours > 24 rejected");
        check(::validate({"x", 1, 1, 1, 29}, 28) == "days", "Original test: days > monthDays rejected");

        ::Tariff eg{{{350, 11, {{200, 1.15}, {350, 1.73}}},
                     {650, 15, {{200, 1.15}, {350, 1.73}, {650, 2.14}}},
                     {1000, 25, {{1000, 2.41}}}},
                    0};
        check(near(::billFor(300, eg), 414) && near(::billFor(550, eg), 932.5) && near(::billFor(651, eg), 1593.91),
              "Original test: Egypt brackets billFor(300)==414, billFor(550)==932.5, billFor(651)==1593.91");

        ::Tariff sa{{{1e12, 0, {{6000, 0.18}, {1e12, 0.30}}}}, 0.15};
        check(near(::billFor(8000, sa), 1932), "Original test: Saudi 8000 kWh + 15% VAT == 1932");
    }

    // 2. SQLite database schema + original seed.sql integration tests
    ecc::SqliteDb db;
    std::string err;
    check(db.open(":memory:", err), "Open isolated :memory: SQLite DB for integration tests");
    check(db.executeSqlFile("db/schema.sql", err), "Execute db/schema.sql");
    check(db.executeSqlFile("db/seed.sql", err), "Execute db/seed.sql");

    auto catalog = db.listCatalogAppliances();
    check(catalog.size() == 15, "Catalog contains all 15 original predefined appliances");

    auto countries = db.listCountries();
    check(countries.size() == 3, "Countries table contains EG, SA, LY");

    auto egCountry = db.findCountry("EG");
    auto saCountry = db.findCountry("SA");
    auto lyCountry = db.findCountry("LY");
    auto egTariff = db.activeTariff("EG");
    auto saTariff = db.activeTariff("SA");
    auto lyTariff = db.activeTariff("LY");

    check(egCountry.has_value() && egTariff.has_value() && egTariff->id == "EG2608",
          "Egypt active tariff loaded from DB (EG2608)");
    check(saCountry.has_value() && saTariff.has_value() && saTariff->id == "SA2018",
          "Saudi active tariff loaded from DB (SA2018)");
    check(lyCountry.has_value() && !lyTariff.has_value(),
          "Libya present in DB without fixed tariff (uses custom price)");

    // 3. Detailed calculation tests matching README sample data
    {
        ecc::CalculationRequest sampleEg{
            "EG", 6, 2026, 30, false, 0.0, 0.0, 0.0, "",
            {{"1", "Air Conditioner", 1500, 1, 8, 25, false}}
        };
        auto out = ecc::calculateDetailed(sampleEg, &egCountry.value(), &egTariff.value());
        check(out.ok && near(out.totalKwh, 300.0) && near(out.totalBill, 414.0),
              "README sample case: Egypt 30d, 1500W AC 8h*25d => 300 kWh, 414 EGP");

        // Egypt > 1000 kWh band (1200 * 2.74 + 40 = 3328 EGP)
        ecc::CalculationRequest upperEg{
            "EG", 6, 2026, 30, false, 0.0, 0.0, 0.0, "",
            {{"1", "Central AC", 4000, 1, 10, 30, false}}
        };
        auto upperOut = ecc::calculateDetailed(upperEg, &egCountry.value(), &egTariff.value());
        check(upperOut.ok && near(upperOut.totalKwh, 1200.0) && near(upperOut.totalBill, 3328.0),
              "Egypt top band (>1000 kWh): 1200 kWh * 2.74 + 40 == 3328.00 EGP");

        // Saudi 8000 kWh via DB blocks
        ecc::CalculationRequest saReq{
            "SA", 7, 2026, 30, false, 0.0, 0.0, 0.0, "",
            {{"1", "AC", 10000, 1, 20, 20, false}, {"2", "Heater", 10000, 1, 20, 20, false}}
        };
        auto saOut = ecc::calculateDetailed(saReq, &saCountry.value(), &saTariff.value());
        check(saOut.ok && near(saOut.totalKwh, 8000.0) && near(saOut.totalBill, 1932.0),
              "DB-backed SA2018 calculation: 8000 kWh + 15% VAT == 1932.00 SAR");

        // Libya without custom price -> rejected with 'price' error
        ecc::CalculationRequest lyMissing{
            "LY", 5, 2026, 0, false, 0.0, 0.0, 0.0, "",
            {{"1", "Fan", 70, 1, 5, 20, false}}
        };
        auto lyMissingOut = ecc::calculateDetailed(lyMissing, &lyCountry.value(), nullptr);
        check(!lyMissingOut.ok && !lyMissingOut.errors.empty() && lyMissingOut.errors[0].code == "price",
              "Libya without custom price prompts user with 'price' error");

        // Libya with custom price (0.15 LYD/kWh, 200 kWh -> 30.000 LYD)
        ecc::CalculationRequest lyCustom{
            "LY", 5, 2026, 0, true, 0.15, 0.0, 0.0, "LYD",
            {{"1", "Heater", 2000, 1, 5, 20, false}}
        };
        auto lyCustomOut = ecc::calculateDetailed(lyCustom, &lyCountry.value(), nullptr);
        check(lyCustomOut.ok && near(lyCustomOut.totalKwh, 200.0) && near(lyCustomOut.totalBill, 30.0, 0.001),
              "Libya with custom price 0.15 LYD/kWh (200 kWh) == 30.000 LYD");
    }

    // 4. Leap-year calendar bounds & validation checks
    {
        check(ecc::daysInMonth(2, 2024) == 29 && ecc::daysInMonth(2, 2026) == 28,
              "Calendar daysInMonth handles leap (2024=29) and non-leap (2026=28) February");

        ecc::CalculationRequest badFeb{
            "EG", 2, 2026, 0, false, 0.0, 0.0, 0.0, "",
            {{"1", "TV", 100, 1, 4, 29, false}}
        };
        auto badFebOut = ecc::calculateDetailed(badFeb, &egCountry.value(), &egTariff.value());
        check(!badFebOut.ok && !badFebOut.errors.empty() && badFebOut.errors[0].code == "days",
              "Reject 29 days in non-leap February 2026");

        ecc::CalculationRequest emptyReq{"EG", 1, 2026, 31, false, 0, 0, 0, "", {}};
        auto emptyOut = ecc::calculateDetailed(emptyReq, &egCountry.value(), &egTariff.value());
        check(!emptyOut.ok && !emptyOut.errors.empty() && emptyOut.errors[0].code == "empty",
              "Reject empty appliance list safely");
    }

    // 5. AuthManager security tests (PBKDF2, CSPRNG, setup lock, rate limiting, TTL expiry)
    {
        ecc::AuthManager auth(db, 1, 3, 60);
        check(auth.needsFirstRunSetup(), "AuthManager detects first-run setup needed when CREATOR_SECRET_CODE unset");

        auto weakSetup = auth.setupFirstRunSecret("123", "10.0.0.1");
        check(!weakSetup.success && weakSetup.httpStatus == 400, "Reject weak creator secret < 6 chars");

        auto okSetup = auth.setupFirstRunSecret("TestCreatorSecret99", "10.0.0.1");
        check(okSetup.success && okSetup.sessionId.size() == 64 && auth.isAuthenticated(okSetup.sessionId),
              "First-run setup creates 256-bit hex session");

        auto doubleSetup = auth.setupFirstRunSecret("AnotherSecret99", "10.0.0.1");
        check(!doubleSetup.success && doubleSetup.httpStatus == 403, "Second setup attempt locked (403 Forbidden)");

        auth.logout(okSetup.sessionId);
        check(!auth.isAuthenticated(okSetup.sessionId), "Logout invalidates session immediately");

        auto f1 = auth.login("wrong1", "192.168.1.50");
        auto f2 = auth.login("wrong2", "192.168.1.50");
        auto f3 = auth.login("wrong3", "192.168.1.50");
        check(f1.httpStatus == 401 && f2.httpStatus == 401 && f3.httpStatus == 429 && f3.retryAfterSeconds > 0,
              "Rate limiter locks out IP after max failed attempts (429 Too Many Requests)");

        auto okLogin = auth.login("TestCreatorSecret99", "192.168.1.51");
        check(okLogin.success && auth.isAuthenticated(okLogin.sessionId), "Valid secret login succeeds");
        std::this_thread::sleep_for(std::chrono::milliseconds(1150));
        check(!auth.isAuthenticated(okLogin.sessionId), "Session expires automatically after TTL");
    }

    std::cout << "\nSummary: " << g_passed << " passed, " << g_failed << " failed.\n";
    return g_failed == 0 ? 0 : 1;
}

// Calculation engine: validation, consumption, tariffs, results. No web or database code.
#pragma once

#include <cmath>
#include <string>
#include <vector>

// ============================================================================
// Original C++17 Core Engine (Appliance, Block, Band, Tariff, Line, Results)
// ============================================================================
struct Appliance {
    std::string name;
    double watts = 0.0;
    double quantity = 1.0;
    double hours = 0.0;
    int days = 0;
};

struct Block {
    double upTo = 0.0;
    double rate = 0.0;
};

struct Band {
    double maxKwh = 0.0;
    double fee = 0.0;
    std::vector<Block> blocks; // chosen by monthly total
};

struct Tariff {
    std::vector<Band> bands;
    double vat = 0.0;
};

struct Line {
    Appliance a;
    double kwh = 0.0;
    double share = 0.0;
    double cost = 0.0;
};

struct Results {
    std::vector<Line> lines;
    double totalKwh = 0.0;
    double totalCost = 0.0;
    size_t highest = 0;
};

// Returns "" when valid, otherwise an error code that the interface translates.
inline std::string validate(const Appliance& a, int monthDays) {
    if (a.name.empty()) return "name";
    if (!std::isfinite(a.watts) || a.watts <= 0) return "watts";
    if (!std::isfinite(a.quantity) || a.quantity < 1 || a.quantity != std::floor(a.quantity)) return "quantity";
    if (!std::isfinite(a.hours) || a.hours <= 0 || a.hours > 24) return "hours";
    if (a.days < 1 || a.days > monthDays) return "days";
    return "";
}

inline double monthlyKwh(const Appliance& a) {
    return a.watts * a.quantity * a.hours * a.days / 1000.0;
}

inline double billFor(double kwh, const Tariff& t) {
    if (kwh <= 0 || t.bands.empty()) return 0;
    const Band* band = &t.bands.back();
    for (const auto& b : t.bands) {
        if (kwh <= b.maxKwh) {
            band = &b;
            break;
        }
    }
    double cost = band->fee;
    double previous = 0;
    for (const auto& block : band->blocks) {
        if (kwh > previous) {
            cost += (std::fmin(kwh, block.upTo) - previous) * block.rate;
        }
        previous = block.upTo;
    }
    return cost * (1 + t.vat);
}

inline Results calculate(const std::vector<Appliance>& items, const Tariff& t) {
    Results r;
    for (const auto& a : items) {
        r.lines.push_back({a, monthlyKwh(a), 0, 0});
        r.totalKwh += r.lines.back().kwh;
    }
    r.totalCost = billFor(r.totalKwh, t);
    for (size_t i = 0; i < r.lines.size(); ++i) {
        Line& l = r.lines[i];
        l.share = r.totalKwh > 0 ? l.kwh / r.totalKwh : 0;
        l.cost = l.share * r.totalCost; // proportional estimate
        if (l.kwh > r.lines[r.highest].kwh) r.highest = i;
    }
    return r;
}

// ============================================================================
// Bilingual API & Metadata Layer (delegates all core math to functions above)
// ============================================================================
namespace ecc {

struct CountryInfo {
    std::string code;
    std::string en;
    std::string ar;
    std::string currency;
};

struct TariffRecord {
    std::string id;
    std::string country;
    std::string effective;
    std::string updated;
    std::string source;
    double vat = 0.0;
    std::string noteEn;
    std::string noteAr;
    ::Tariff coreTariff;
};

struct ApplianceCatalogItem {
    int id = 0;
    std::string en;
    std::string ar;
    double watts = 0.0;
};

struct RequestAppliance {
    std::string id;
    std::string name;
    double watts = 0.0;
    double quantity = 1.0;
    double hoursPerDay = 0.0;
    int daysPerMonth = 0;
    bool isCustom = false;
};

struct CalculationRequest {
    std::string countryCode;
    int month = 1;
    int year = 2026;
    int explicitMonthDays = 0; // Optional legacy monthDays (28..31)
    bool useCustomRate = false;
    double customPricePerKwh = 0.0;
    double customVatPercent = 0.0;
    double customFixedFee = 0.0;
    std::string customCurrencyCode;
    std::vector<RequestAppliance> appliances;
};

struct ValidationError {
    std::string field;
    int index = -1;
    std::string code;
    std::string messageEn;
    std::string messageAr;
};

struct BreakdownBlock {
    std::string labelEn;
    std::string labelAr;
    double kwh = 0.0;
    double ratePerKwh = 0.0;
    double cost = 0.0;
};

struct BreakdownLine {
    std::string id;
    std::string name;
    double watts = 0.0;
    int quantity = 1;
    double hoursPerDay = 0.0;
    int daysPerMonth = 0;
    bool isCustom = false;
    double monthlyKwh = 0.0;
    double sharePercent = 0.0;
    double estimatedCost = 0.0;
};

struct Tip {
    std::string category;
    std::string titleEn;
    std::string titleAr;
    std::string bodyEn;
    std::string bodyAr;
    double savingAmount = 0.0;
};

struct DetailedResults {
    bool ok = false;
    std::vector<ValidationError> errors;

    int month = 1;
    int year = 2026;
    int maxDaysInMonth = 31;

    std::string countryCode;
    std::string countryNameEn;
    std::string countryNameAr;
    std::string currencyCode;
    bool isCustomRate = false;
    bool hasVerifiedTariff = false;

    std::string tariffId;
    std::string effectiveDate;
    std::string updatedDate;
    std::string source;
    std::string noteEn;
    std::string noteAr;
    std::string activeBandLabelEn;
    std::string activeBandLabelAr;

    double totalKwh = 0.0;
    double energySubtotal = 0.0;
    double fixedServiceFee = 0.0;
    double vatAmount = 0.0;
    double vatRate = 0.0;
    double totalBill = 0.0;

    bool hasHighestConsumer = false;
    size_t highestIndex = 0;
    std::string highestApplianceName;
    double highestApplianceKwh = 0.0;
    double highestApplianceShare = 0.0;

    std::vector<BreakdownBlock> blocks;
    std::vector<BreakdownLine> lines;
    std::vector<Tip> tips;
};

int daysInMonth(int month, int year);
double roundTo(double value, int decimals);
std::vector<ValidationError> validateRequest(
    const CalculationRequest& req,
    const CountryInfo* country,
    const TariffRecord* tariff
);
DetailedResults calculateDetailed(
    const CalculationRequest& req,
    const CountryInfo* country,
    const TariffRecord* tariff
);

} // namespace ecc

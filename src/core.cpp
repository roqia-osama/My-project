#include "core.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace ecc {

namespace {

std::string trimCopy(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) {
        --end;
    }
    return s.substr(start, end - start);
}

std::string formatNum(double val, int decimals = 2) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(decimals) << val;
    return oss.str();
}

bool isLeapYear(int year) {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

bool containsIgnoreCase(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) return false;
    std::string h = haystack;
    std::string n = needle;
    std::transform(h.begin(), h.end(), h.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    std::transform(n.begin(), n.end(), n.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return h.find(n) != std::string::npos;
}

std::string formatBandRangeEn(double prev, double upTo) {
    if (upTo >= 1e11) {
        if (prev <= 0.0) return "All consumption";
        return "Above " + formatNum(prev, 0) + " kWh";
    }
    return formatNum(prev, 0) + "–" + formatNum(upTo, 0) + " kWh";
}

std::string formatBandRangeAr(double prev, double upTo) {
    if (upTo >= 1e11) {
        if (prev <= 0.0) return "كامل الاستهلاك";
        return "أكثر من " + formatNum(prev, 0) + " ك.و.س";
    }
    return formatNum(prev, 0) + "–" + formatNum(upTo, 0) + " ك.و.س";
}

std::vector<Tip> generateTips(const DetailedResults& res, const ::Tariff& activeTariff, const std::vector<::Appliance>& origItems) {
    std::vector<Tip> tips;
    if (res.lines.empty() || res.totalKwh <= 0.0) {
        return tips;
    }

    // 1. Heavy power + long runtime tip (matches original main.cpp rule: watts >= 1000 && hours >= 4)
    for (const auto& l : res.lines) {
        if (l.watts >= 1000.0 && l.hoursPerDay >= 4.0) {
            Tip t;
            t.category = "heavy";
            t.titleEn = "High-power appliance running long hours: " + l.name;
            t.titleAr = "جهاز عالي القدرة يعمل لساعات طويلة: " + l.name;
            t.bodyEn = l.name + " (" + formatNum(l.watts, 0) + " W for " + formatNum(l.hoursPerDay, 1) +
                       " h/day) draws substantial energy. Reduce its daily running time or optimize thermostat/timer settings.";
            t.bodyAr = "جهاز «" + l.name + "» (" + formatNum(l.watts, 0) + " واط لمدة " + formatNum(l.hoursPerDay, 1) +
                       " ساعة/يوم) يستهلك طاقة مرتفعة. قلّل ساعات تشغيله اليومية أو اضبط المؤقت ودرجة الحرارة.";
            tips.push_back(t);
            break;
        }
    }

    // 2. Highest-consuming appliance 1-hour-less savings computed using ::billFor()
    if (res.hasHighestConsumer && res.highestIndex < origItems.size()) {
        const auto& topApp = origItems[res.highestIndex];
        const auto& topLine = res.lines[res.highestIndex];
        double savedKwh = (topApp.hours > 0.0) ? (topLine.monthlyKwh * std::fmin(1.0, topApp.hours) / topApp.hours) : 0.0;
        double savedCost = std::max(0.0, ::billFor(res.totalKwh, activeTariff) - ::billFor(std::max(0.0, res.totalKwh - savedKwh), activeTariff));
        int dec = (res.currencyCode == "LYD") ? 3 : 2;

        Tip t;
        t.category = "top";
        t.savingAmount = roundTo(savedCost, dec);
        t.titleEn = "Highest consumer: " + topApp.name + " (" + formatNum(res.highestApplianceShare, 1) + "%)";
        t.titleAr = "الأعلى استهلاكاً: " + topApp.name + " (" + formatNum(res.highestApplianceShare, 1) + "%)";
        t.bodyEn = topApp.name + " consumes " + formatNum(topLine.monthlyKwh, 2) + " kWh/month. Reducing it by 1 hour/day saves ~" +
                   formatNum(savedKwh, 2) + " kWh and about " + formatNum(savedCost, dec) + " " + res.currencyCode + " on your bill.";
        t.bodyAr = "يستهلك «" + topApp.name + "» نحو " + formatNum(topLine.monthlyKwh, 2) +
                   " ك.و.س شهرياً. تقليل تشغيله ساعة واحدة يومياً يوفر حوالي " + formatNum(savedKwh, 2) +
                   " ك.و.س ونحو " + formatNum(savedCost, dec) + " " + res.currencyCode + " من الفاتورة.";
        tips.push_back(t);
    }

    // 3. Standby / LED lighting baseline tip (matches original standby tip)
    {
        bool hasElectronics = false;
        for (const auto& l : res.lines) {
            if (containsIgnoreCase(l.name, "tv") || containsIgnoreCase(l.name, "television") ||
                containsIgnoreCase(l.name, "desktop") || containsIgnoreCase(l.name, "laptop") ||
                containsIgnoreCase(l.name, "microwave") || containsIgnoreCase(l.name, "تلفزيون") ||
                containsIgnoreCase(l.name, "حاسوب") || containsIgnoreCase(l.name, "ميكروويف")) {
                hasElectronics = true;
                break;
            }
        }
        Tip t;
        t.category = "standby";
        t.titleEn = "Cut standby loads & use LED lighting";
        t.titleAr = "تقليل استهلاك وضع الاستعداد واستخدام إضاءة LED";
        t.bodyEn = hasElectronics
                       ? "Electronics such as TVs, computers, and microwaves still draw standby power when idle. Switch them off at the socket overnight and rely on LED lighting."
                       : "Switch unused devices off at the wall socket to eliminate standby power draw and replace older bulbs with high-efficiency LED lighting.";
        t.bodyAr = hasElectronics
                       ? "تستمر الأجهزة الإلكترونية كالتلفزيون والحاسوب والميكروويف في سحب تيار بسيط في وضع الاستعداد. افصلها من المقبس عند عدم الاستخدام واستخدم إضاءة LED."
                       : "افصل الأجهزة غير المستخدمة من المقبس لمنع سحب الطاقة في وضع الاستعداد واستخدم مصابيح LED الموفرة للطاقة.";
        tips.push_back(t);
    }

    return tips;
}

} // namespace

int daysInMonth(int month, int year) {
    switch (month) {
        case 1: case 3: case 5: case 7: case 8: case 10: case 12:
            return 31;
        case 4: case 6: case 9: case 11:
            return 30;
        case 2:
            return isLeapYear(year) ? 29 : 28;
        default:
            return 0;
    }
}

double roundTo(double value, int decimals) {
    if (!std::isfinite(value)) return 0.0;
    double factor = std::pow(10.0, decimals);
    return std::round(value * factor) / factor;
}

std::vector<ValidationError> validateRequest(
    const CalculationRequest& req,
    const CountryInfo* country,
    const TariffRecord* tariff
) {
    std::vector<ValidationError> errors;

    int maxDays = 31;
    if (req.explicitMonthDays > 0) {
        if (req.explicitMonthDays < 28 || req.explicitMonthDays > 31) {
            errors.push_back({
                "monthDays", -1, "days",
                "Days in month must be between 28 and 31.",
                "يجب أن يكون عدد أيام الشهر بين 28 و31 يوماً."
            });
        } else {
            maxDays = req.explicitMonthDays;
        }
    } else {
        if (req.month < 1 || req.month > 12) {
            errors.push_back({
                "month", -1, "INVALID_MONTH",
                "Month must be an integer between 1 and 12.",
                "يجب أن يكون رقم الشهر بين 1 و12."
            });
        }
        if (req.year < 2000 || req.year > 2100) {
            errors.push_back({
                "year", -1, "INVALID_YEAR",
                "Year must be between 2000 and 2100.",
                "يجب أن تكون السنة بين 2000 و2100."
            });
        }
        if (req.month >= 1 && req.month <= 12) {
            maxDays = daysInMonth(req.month, req.year);
        }
    }

    if (!country && !req.useCustomRate) {
        errors.push_back({
            "countryCode", -1, "UNKNOWN_COUNTRY",
            "Please select a supported country or enable custom tariff mode.",
            "يرجى اختيار دولة مدعومة أو تفعيل وضع التعريفة المخصصة."
        });
    }

    bool requiresCustomPrice = req.useCustomRate || (country != nullptr && tariff == nullptr);
    if (requiresCustomPrice) {
        if (!std::isfinite(req.customPricePerKwh) || req.customPricePerKwh <= 0.0) {
            errors.push_back({
                "customPricePerKwh", -1, "price",
                (country && !tariff && !req.useCustomRate)
                    ? ("No verified tariff is available for " + country->en + ". Please enter a custom price per kWh greater than 0.")
                    : "Custom price per kWh must be greater than zero.",
                (country && !tariff && !req.useCustomRate)
                    ? ("لا توجد تعريفة موثقة لدولة " + country->ar + ". يرجى إدخال سعر مخصص للكيلووات ساعة أكبر من الصفر.")
                    : "يجب أن يكون السعر المخصص للكيلووات ساعة أكبر من الصفر."
            });
        }
        if (!std::isfinite(req.customVatPercent) || req.customVatPercent < 0.0 || req.customVatPercent > 100.0) {
            errors.push_back({
                "customVatPercent", -1, "INVALID_CUSTOM_VAT",
                "Custom VAT percentage must be between 0% and 100%.",
                "يجب أن تكون نسبة الضريبة المخصصة بين 0% و100%."
            });
        }
        if (!std::isfinite(req.customFixedFee) || req.customFixedFee < 0.0) {
            errors.push_back({
                "customFixedFee", -1, "INVALID_CUSTOM_FIXED_FEE",
                "Custom monthly fixed fee cannot be negative.",
                "لا يمكن أن تكون الرسوم الشهرية الثابتة قيمة سالبة."
            });
        }
    }

    if (req.appliances.empty()) {
        errors.push_back({
            "appliances", -1, "empty",
            "Please add at least one appliance before calculating.",
            "يرجى إضافة جهاز واحد على الأقل قبل الحساب."
        });
        return errors;
    }

    if (req.appliances.size() > 200) {
        errors.push_back({
            "appliances", -1, "TOO_MANY_APPLIANCES",
            "A maximum of 200 appliance entries is allowed per calculation.",
            "الحد الأقصى هو 200 جهاز في العملية الواحدة."
        });
        return errors;
    }

    for (size_t i = 0; i < req.appliances.size(); ++i) {
        const auto& raw = req.appliances[i];
        int idx = static_cast<int>(i);
        ::Appliance coreApp{
            trimCopy(raw.name),
            raw.watts,
            raw.quantity,
            raw.hoursPerDay,
            raw.daysPerMonth
        };
        std::string errCode = ::validate(coreApp, maxDays);
        if (!errCode.empty()) {
            if (errCode == "name") {
                errors.push_back({
                    "name", idx, "name",
                    "Appliance #" + std::to_string(idx + 1) + ": Appliance name cannot be empty.",
                    "الجهاز رقم " + std::to_string(idx + 1) + ": اسم الجهاز لا يمكن أن يكون فارغاً."
                });
            } else if (errCode == "watts") {
                errors.push_back({
                    "watts", idx, "watts",
                    "Appliance #" + std::to_string(idx + 1) + ": Power rating (W) must be above zero.",
                    "الجهاز رقم " + std::to_string(idx + 1) + ": القدرة الكهربائية (واط) يجب أن تكون أكبر من صفر."
                });
            } else if (errCode == "quantity") {
                errors.push_back({
                    "quantity", idx, "quantity",
                    "Appliance #" + std::to_string(idx + 1) + ": Quantity must be a positive whole number.",
                    "الجهاز رقم " + std::to_string(idx + 1) + ": العدد يجب أن يكون رقماً صحيحاً موجباً."
                });
            } else if (errCode == "hours") {
                errors.push_back({
                    "hoursPerDay", idx, "hours",
                    "Appliance #" + std::to_string(idx + 1) + ": Operating hours per day must be above 0 and at most 24.",
                    "الجهاز رقم " + std::to_string(idx + 1) + ": ساعات التشغيل اليومية يجب أن تكون أكبر من 0 ولا تتجاوز 24 ساعة."
                });
            } else if (errCode == "days") {
                errors.push_back({
                    "daysPerMonth", idx, "days",
                    "Appliance #" + std::to_string(idx + 1) + ": Days must be between 1 and " + std::to_string(maxDays) + " for the selected month.",
                    "الجهاز رقم " + std::to_string(idx + 1) + ": أيام التشغيل يجب أن تكون بين 1 و" + std::to_string(maxDays) + " يوماً للشهر المحدد."
                });
            }
        }
    }

    return errors;
}

DetailedResults calculateDetailed(
    const CalculationRequest& req,
    const CountryInfo* country,
    const TariffRecord* tariff
) {
    DetailedResults out;
    out.month = req.month;
    out.year = req.year;
    out.maxDaysInMonth = req.explicitMonthDays > 0 ? req.explicitMonthDays : daysInMonth(req.month, req.year);

    auto errors = validateRequest(req, country, tariff);
    if (!errors.empty()) {
        out.ok = false;
        out.errors = std::move(errors);
        return out;
    }

    bool usingCustom = req.useCustomRate || (tariff == nullptr);
    ::Tariff activeTariff;
    if (usingCustom) {
        activeTariff.vat = req.customVatPercent / 100.0;
        activeTariff.bands.push_back({1e12, req.customFixedFee, {{1e12, req.customPricePerKwh}}});
    } else {
        activeTariff = tariff->coreTariff;
    }

    out.ok = true;
    out.countryCode = country ? country->code : "CUSTOM";
    out.countryNameEn = country ? country->en : "Custom Region";
    out.countryNameAr = country ? country->ar : "منطقة مخصصة";

    std::string currency = trimCopy(req.customCurrencyCode);
    if (currency.empty() && country) currency = country->currency;
    if (currency.empty()) currency = "USD";
    out.currencyCode = currency;

    out.isCustomRate = usingCustom;
    out.hasVerifiedTariff = !usingCustom && (tariff != nullptr);
    out.vatRate = activeTariff.vat;

    if (usingCustom) {
        out.tariffId = "CUSTOM";
        out.effectiveDate = "User-defined";
        out.updatedDate = "Current session";
        out.source = "User-entered custom price per kWh";
        out.noteEn = "Using your custom rate (" + formatNum(req.customPricePerKwh, 4) + " " + currency + "/kWh" +
                     (req.customVatPercent > 0 ? ", " + formatNum(req.customVatPercent, 1) + "% VAT" : ", no VAT") +
                     (req.customFixedFee > 0 ? ", " + formatNum(req.customFixedFee, 2) + " " + currency + " fee" : ", no fixed fees") +
                     "). Estimate only.";
        out.noteAr = "يتم الحساب بسعرك المخصص (" + formatNum(req.customPricePerKwh, 4) + " " + currency + "/ك.و.س" +
                     (req.customVatPercent > 0 ? "، ضريبة " + formatNum(req.customVatPercent, 1) + "%" : "، دون ضرائب") +
                     (req.customFixedFee > 0 ? "، رسوم ثابتة " + formatNum(req.customFixedFee, 2) + " " + currency : "، دون رسوم ثابتة") +
                     "). نتيجة تقديرية.";
    } else {
        out.tariffId = tariff->id;
        out.effectiveDate = tariff->effective;
        out.updatedDate = tariff->updated;
        out.source = tariff->source;
        out.noteEn = tariff->noteEn;
        out.noteAr = tariff->noteAr;
    }

    // Build original ::Appliance vector and invoke the exact ::calculate() C++ engine
    std::vector<::Appliance> coreItems;
    coreItems.reserve(req.appliances.size());
    for (const auto& item : req.appliances) {
        coreItems.push_back({
            trimCopy(item.name),
            item.watts,
            item.quantity,
            item.hoursPerDay,
            item.daysPerMonth
        });
    }

    ::Results coreRes = ::calculate(coreItems, activeTariff);
    int costDecimals = (out.currencyCode == "LYD") ? 3 : 2;

    out.totalKwh = roundTo(coreRes.totalKwh, 2);
    out.totalBill = roundTo(coreRes.totalCost, costDecimals);
    out.highestIndex = coreRes.highest;

    // Extract active band & block breakdown matching exact ::billFor() logic
    if (coreRes.totalKwh > 0.0 && !activeTariff.bands.empty()) {
        const ::Band* activeBand = &activeTariff.bands.back();
        for (const auto& b : activeTariff.bands) {
            if (coreRes.totalKwh <= b.maxKwh) {
                activeBand = &b;
                break;
            }
        }
        out.fixedServiceFee = roundTo(activeBand->fee, costDecimals);
        out.activeBandLabelEn = activeBand->maxKwh >= 1e11
                                    ? (usingCustom ? "Custom Flat Rate" : "Active Upper Band")
                                    : ("Band up to " + formatNum(activeBand->maxKwh, 0) + " kWh");
        out.activeBandLabelAr = activeBand->maxKwh >= 1e11
                                    ? (usingCustom ? "سعر مخصص موحد" : "الشريحة العليا الفعالة")
                                    : ("شريحة حتى " + formatNum(activeBand->maxKwh, 0) + " ك.و.س");

        double previous = 0.0;
        double energySum = 0.0;
        for (const auto& blk : activeBand->blocks) {
            if (coreRes.totalKwh > previous) {
                double slice = std::fmin(coreRes.totalKwh, blk.upTo) - previous;
                double sliceCost = slice * blk.rate;
                energySum += sliceCost;

                BreakdownBlock bb;
                bb.labelEn = usingCustom ? "Custom Rate" : formatBandRangeEn(previous, blk.upTo);
                bb.labelAr = usingCustom ? "سعر مخصص" : formatBandRangeAr(previous, blk.upTo);
                bb.kwh = roundTo(slice, 2);
                bb.ratePerKwh = blk.rate;
                bb.cost = roundTo(sliceCost, costDecimals);
                out.blocks.push_back(std::move(bb));
            }
            previous = blk.upTo;
        }
        out.energySubtotal = roundTo(energySum, costDecimals);
        out.vatAmount = roundTo((energySum + activeBand->fee) * activeTariff.vat, costDecimals);
    }

    // Populate per-appliance lines from ::calculate() output
    for (size_t i = 0; i < coreRes.lines.size(); ++i) {
        const auto& cl = coreRes.lines[i];
        const auto& reqApp = req.appliances[i];
        BreakdownLine line;
        line.id = reqApp.id.empty() ? std::to_string(i + 1) : reqApp.id;
        line.name = cl.a.name;
        line.watts = cl.a.watts;
        line.quantity = static_cast<int>(cl.a.quantity);
        line.hoursPerDay = cl.a.hours;
        line.daysPerMonth = cl.a.days;
        line.isCustom = reqApp.isCustom;
        line.monthlyKwh = roundTo(cl.kwh, 2);
        line.sharePercent = roundTo(cl.share * 100.0, 1);
        line.estimatedCost = roundTo(cl.cost, costDecimals);
        out.lines.push_back(std::move(line));
    }

    if (!out.lines.empty() && coreRes.highest < out.lines.size()) {
        out.hasHighestConsumer = true;
        out.highestApplianceName = out.lines[coreRes.highest].name;
        out.highestApplianceKwh = out.lines[coreRes.highest].monthlyKwh;
        out.highestApplianceShare = out.lines[coreRes.highest].sharePercent;
    }

    out.tips = generateTips(out, activeTariff, coreItems);
    return out;
}

} // namespace ecc

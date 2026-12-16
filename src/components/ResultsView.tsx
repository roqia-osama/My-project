import React from 'react';
import { ArrowLeft, ArrowRight, Lightbulb, Info, Zap } from 'lucide-react';
import { getT } from '../i18n';
import type { CalculationResults, Lang, PageTab } from '../types';
import { Charts } from './Charts';

interface ResultsViewProps {
  lang: Lang;
  results: CalculationResults | null;
  onNavigate: (tab: PageTab) => void;
}

export const ResultsView: React.FC<ResultsViewProps> = ({ lang, results, onNavigate }) => {
  const t = getT(lang);
  const isRtl = lang === 'ar';
  const BackIcon = isRtl ? ArrowRight : ArrowLeft;

  if (!results || !results.ok) {
    return (
      <div className="max-w-4xl mx-auto px-4 sm:px-6 lg:px-8 py-16 text-center">
        <div className="bg-white border border-slate-200 rounded-xl p-10 space-y-4">
          <div className="w-12 h-12 rounded-xl bg-[#E0F2FE] text-[#0A192F] flex items-center justify-center mx-auto">
            <Zap className="w-6 h-6" />
          </div>
          <h1 className="text-2xl font-bold text-[#0A192F]">{t.results.emptyTitle}</h1>
          <p className="text-sm text-slate-600 max-w-md mx-auto">{t.results.emptyDesc}</p>
          <button
            type="button"
            onClick={() => onNavigate('calculator')}
            className="inline-flex items-center gap-2 bg-[#0A192F] hover:bg-[#112240] text-white text-sm font-semibold px-6 py-3 rounded-lg transition-colors cursor-pointer"
          >
            <span>{t.results.goToCalc}</span>
          </button>
        </div>
      </div>
    );
  }

  const decimals = results.currencyCode === 'LYD' ? 3 : 2;
  const currencyLabel = results.currencyCode;
  const countryLabel = lang === 'ar' ? results.countryNameAr : results.countryNameEn;
  const activeTierLabel = lang === 'ar' ? results.activeBandLabelAr : results.activeBandLabelEn;
  const appliedSummary = `${results.tariffId} (${results.effectiveDate})`;
  const assumptions = lang === 'ar' ? results.noteAr : results.noteEn;
  const sourceName = results.source;

  return (
    <div className="max-w-6xl mx-auto px-4 sm:px-6 lg:px-8 py-10 space-y-8">
      {/* Header */}
      <div className="flex flex-col sm:flex-row sm:items-center justify-between gap-4">
        <div>
          <p className="text-xs font-medium text-[#0284C7] mb-1">
            {countryLabel} · {results.isCustomRate ? t.results.customLabel : t.results.officialLabel}
          </p>
          <h1 className="text-2xl sm:text-3xl font-bold text-[#0A192F]">{t.results.title}</h1>
        </div>
        <button
          type="button"
          onClick={() => onNavigate('calculator')}
          className="inline-flex items-center justify-center gap-2 border border-slate-300 hover:border-[#0A192F] text-[#0A192F] text-sm font-medium px-4 py-2.5 rounded-lg transition-colors whitespace-nowrap shrink-0 cursor-pointer"
        >
          <BackIcon className="w-4 h-4" />
          <span>{t.results.recalculate}</span>
        </button>
      </div>

      {/* Estimate Disclaimer Banner */}
      <div className="flex items-start gap-3 p-4 rounded-xl bg-[#F0F9FF] border border-[#BAE6FD] text-sm text-[#0A192F]">
        <Info className="w-4 h-4 text-[#0284C7] shrink-0 mt-0.5" />
        <p>{t.results.estimateBanner}</p>
      </div>

      {/* 4-KPI Summary Strip */}
      <div className="grid grid-cols-1 sm:grid-cols-2 lg:grid-cols-4 gap-4">
        <div className="bg-[#0A192F] text-white rounded-xl p-5 border border-[#1E3A8A]">
          <p className="text-xs text-[#7DD3FC] font-medium">{t.results.kpiTotalKwh}</p>
          <p className="font-num text-2xl sm:text-3xl font-bold mt-2">
            {results.totalKwh.toFixed(2)}
          </p>
          <p className="text-xs text-slate-300 mt-1">{t.results.kwhUnit}</p>
        </div>

        <div className="bg-white rounded-xl p-5 border border-slate-200">
          <p className="text-xs text-slate-500 font-medium">{t.results.kpiEstimatedBill}</p>
          <p className="font-num text-2xl sm:text-3xl font-bold text-[#0A192F] mt-2">
            {results.totalBill.toFixed(decimals)}{' '}
            <span className="text-base font-semibold text-[#0284C7]">{currencyLabel}</span>
          </p>
          <p className="text-xs text-slate-500 mt-1">{countryLabel}</p>
        </div>

        <div className="bg-white rounded-xl p-5 border border-slate-200">
          <p className="text-xs text-slate-500 font-medium">{t.results.kpiActiveTier}</p>
          <p className="text-base font-semibold text-[#0A192F] mt-2 leading-snug">
            {activeTierLabel || appliedSummary}
          </p>
          <p className="text-xs text-slate-500 mt-1 truncate" title={sourceName}>
            {results.isCustomRate ? t.results.customLabel : appliedSummary}
          </p>
        </div>

        <div className="bg-white rounded-xl p-5 border border-[#F9D5E5]">
          <p className="text-xs text-slate-500 font-medium">{t.results.kpiHighestDevice}</p>
          <p className="text-base font-bold text-[#0A192F] mt-2 truncate">
            {results.highestApplianceName}
          </p>
          <p className="font-num text-xs text-slate-600 mt-1">
            {results.highestApplianceKwh.toFixed(2)} kWh · {results.highestApplianceShare.toFixed(1)}% {t.results.shareOfTotal}
          </p>
        </div>
      </div>

      {/* Charts */}
      <section className="space-y-4">
        <h2 className="text-lg font-semibold text-[#0A192F]">{t.results.chartsTitle}</h2>
        <Charts
          lines={results.lines}
          totalKwh={results.totalKwh}
          lang={lang}
          barTitle={t.results.barChartTitle}
          pieTitle={t.results.pieChartTitle}
        />
      </section>

      {/* Tariff & Cost Breakdown */}
      <section className="bg-white border border-slate-200 rounded-xl p-6 space-y-5">
        <h2 className="text-lg font-semibold text-[#0A192F]">{t.results.billingBreakdownTitle}</h2>

        <div className="overflow-x-auto">
          <table className="w-full text-sm text-start border-collapse">
            <thead>
              <tr className="border-b border-slate-200 text-xs text-slate-500">
                <th className="py-2.5 pe-4 text-start font-medium">{t.results.bandCol}</th>
                <th className="py-2.5 px-4 text-end font-medium">{t.results.kwhCol}</th>
                <th className="py-2.5 px-4 text-end font-medium">{t.results.rateCol}</th>
                <th className="py-2.5 ps-4 text-end font-medium">{t.results.costCol}</th>
              </tr>
            </thead>
            <tbody className="divide-y divide-slate-100">
              {results.blocks.map((blk, i) => (
                <tr key={i}>
                  <td className="py-3 pe-4 text-[#0A192F] font-medium">
                    {lang === 'ar' ? blk.labelAr : blk.labelEn}
                  </td>
                  <td className="py-3 px-4 text-end font-num text-slate-700">
                    {blk.kwh.toFixed(2)}
                  </td>
                  <td className="py-3 px-4 text-end font-num text-slate-700">
                    {blk.ratePerKwh.toFixed(decimals === 3 ? 3 : 2)} {currencyLabel}
                  </td>
                  <td className="py-3 ps-4 text-end font-num font-semibold text-[#0A192F]">
                    {blk.cost.toFixed(decimals)} {currencyLabel}
                  </td>
                </tr>
              ))}
            </tbody>
          </table>
        </div>

        <div className="grid grid-cols-1 sm:grid-cols-2 lg:grid-cols-4 gap-4 pt-4 border-t border-slate-200 text-sm">
          <div>
            <p className="text-xs text-slate-500">{t.results.energySubtotal}</p>
            <p className="font-num font-semibold text-[#0A192F] mt-1">
              {results.energySubtotal.toFixed(decimals)} {currencyLabel}
            </p>
          </div>
          <div>
            <p className="text-xs text-slate-500">{t.results.fixedServiceFee}</p>
            <p className="font-num font-semibold text-[#0A192F] mt-1">
              {results.fixedServiceFee.toFixed(decimals)} {currencyLabel}
            </p>
          </div>
          <div>
            <p className="text-xs text-slate-500">
              {t.results.vatCharge} ({(results.vatRate * 100).toFixed(0)}%)
            </p>
            <p className="font-num font-semibold text-[#0A192F] mt-1">
              {results.vatAmount.toFixed(decimals)} {currencyLabel}
            </p>
          </div>
          <div>
            <p className="text-xs text-[#0284C7] font-semibold">{t.results.totalEstimated}</p>
            <p className="font-num font-bold text-lg text-[#0A192F] mt-0.5">
              {results.totalBill.toFixed(decimals)} {currencyLabel}
            </p>
          </div>
        </div>
      </section>

      {/* Appliance Breakdown Table (Desktop) + Cards (Mobile) */}
      <section className="bg-white border border-slate-200 rounded-xl p-6 space-y-4">
        <div>
          <h2 className="text-lg font-semibold text-[#0A192F]">{t.results.tableTitle}</h2>
          <p className="text-xs text-slate-500 mt-1">{t.results.proportionalNote}</p>
        </div>

        {/* Desktop Table */}
        <div className="hidden md:block overflow-x-auto">
          <table className="w-full text-sm border-collapse">
            <thead>
              <tr className="border-b border-slate-200 text-xs text-slate-500">
                <th className="py-2.5 pe-4 text-start font-medium">{t.results.colAppliance}</th>
                <th className="py-2.5 px-3 text-end font-medium">{t.results.colPower}</th>
                <th className="py-2.5 px-3 text-end font-medium">{t.results.colQty}</th>
                <th className="py-2.5 px-3 text-end font-medium">{t.results.colHours}</th>
                <th className="py-2.5 px-3 text-end font-medium">{t.results.colDays}</th>
                <th className="py-2.5 px-3 text-end font-medium">{t.results.colKwh}</th>
                <th className="py-2.5 px-3 text-end font-medium">{t.results.colShare}</th>
                <th className="py-2.5 ps-3 text-end font-medium">{t.results.colEstCost}</th>
              </tr>
            </thead>
            <tbody className="divide-y divide-slate-100">
              {results.lines.map((line) => (
                <tr key={line.id} className="hover:bg-slate-50/70">
                  <td className="py-3 pe-4 font-medium text-[#0A192F]">{line.name}</td>
                  <td className="py-3 px-3 text-end font-num text-slate-700">{line.watts}</td>
                  <td className="py-3 px-3 text-end font-num text-slate-700">{line.quantity}</td>
                  <td className="py-3 px-3 text-end font-num text-slate-700">{line.hoursPerDay}</td>
                  <td className="py-3 px-3 text-end font-num text-slate-700">{line.daysPerMonth}</td>
                  <td className="py-3 px-3 text-end font-num font-semibold text-[#0A192F]">
                    {line.monthlyKwh.toFixed(2)}
                  </td>
                  <td className="py-3 px-3 text-end font-num text-[#0284C7] font-medium">
                    {line.sharePercent.toFixed(1)}%
                  </td>
                  <td className="py-3 ps-3 text-end font-num font-semibold text-[#0A192F]">
                    {line.estimatedCost.toFixed(decimals)} {currencyLabel}
                  </td>
                </tr>
              ))}
            </tbody>
          </table>
        </div>

        {/* Mobile Cards */}
        <div className="md:hidden space-y-3">
          {results.lines.map((line) => (
            <div key={line.id} className="p-4 rounded-lg border border-slate-200 space-y-2">
              <div className="flex items-center justify-between gap-2">
                <span className="font-semibold text-sm text-[#0A192F]">{line.name}</span>
                <span className="font-num text-xs font-semibold text-[#0284C7]">
                  {line.sharePercent.toFixed(1)}%
                </span>
              </div>
              <p className="text-xs text-slate-500 font-num">
                {line.watts} W · x{line.quantity} · {line.hoursPerDay} h/d · {line.daysPerMonth} d/mo
              </p>
              <div className="flex items-center justify-between pt-2 border-t border-slate-100 text-sm">
                <span className="font-num font-semibold text-[#0A192F]">
                  {line.monthlyKwh.toFixed(2)} kWh
                </span>
                <span className="font-num font-semibold text-[#0A192F]">
                  ~{line.estimatedCost.toFixed(decimals)} {currencyLabel}
                </span>
              </div>
            </div>
          ))}
        </div>
      </section>

      {/* Personalized Saving Tips */}
      {results.tips.length > 0 && (
        <section className="bg-white border border-slate-200 rounded-xl p-6 space-y-4">
          <div className="flex items-center gap-2.5">
            <Lightbulb className="w-5 h-5 text-[#0284C7]" />
            <h2 className="text-lg font-semibold text-[#0A192F]">{t.results.tipsTitle}</h2>
          </div>
          <div className="grid grid-cols-1 md:grid-cols-2 gap-4">
            {results.tips.map((tip, idx) => (
              <div key={idx} className="p-4 rounded-lg bg-slate-50 border border-slate-200 space-y-1.5">
                <h3 className="text-sm font-semibold text-[#0A192F]">
                  {lang === 'ar' ? tip.titleAr : tip.titleEn}
                </h3>
                <p className="text-xs sm:text-sm text-slate-600 leading-relaxed">
                  {lang === 'ar' ? tip.bodyAr : tip.bodyEn}
                </p>
              </div>
            ))}
          </div>
        </section>
      )}

      {/* Tariff Reference & Assumptions */}
      <section className="bg-slate-50 border border-slate-200 rounded-xl p-6 space-y-2 text-xs text-slate-600">
        <p className="font-semibold text-sm text-[#0A192F]">{t.results.sourceInfoTitle}</p>
        <p>
          <strong>{appliedSummary}</strong> · {results.effectiveDate}
        </p>
        <p className="leading-relaxed">{assumptions}</p>
      </section>
    </div>
  );
};

import React, { useState } from 'react';
import { Plus, Trash2, Pencil, Calculator, RotateCcw, Sparkles, AlertCircle, Check } from 'lucide-react';
import { getT } from '../i18n';
import type {
  ApplianceInput,
  CatalogAppliance,
  CalculationResults,
  Lang,
  TariffInfo,
  ValidationError,
} from '../types';

interface CalculatorViewProps {
  lang: Lang;
  catalog: CatalogAppliance[];
  tariffs: TariffInfo[];
  appliances: ApplianceInput[];
  setAppliances: React.Dispatch<React.SetStateAction<ApplianceInput[]>>;
  countryCode: string;
  setCountryCode: (c: string) => void;
  month: number;
  setMonth: (m: number) => void;
  year: number;
  setYear: (y: number) => void;
  useCustomRate: boolean;
  setUseCustomRate: (v: boolean) => void;
  customPricePerKwh: string;
  setCustomPricePerKwh: (v: string) => void;
  customVatPercent: string;
  setCustomVatPercent: (v: string) => void;
  customFixedFee: string;
  setCustomFixedFee: (v: string) => void;
  customCurrencyCode: string;
  setCustomCurrencyCode: (v: string) => void;
  onCalculated: (results: CalculationResults) => void;
}

function getMaxDaysInMonth(month: number, year: number): number {
  if (month === 2) {
    const leap = (year % 4 === 0 && year % 100 !== 0) || year % 400 === 0;
    return leap ? 29 : 28;
  }
  if ([4, 6, 9, 11].includes(month)) return 30;
  return 31;
}

export const CalculatorView: React.FC<CalculatorViewProps> = ({
  lang,
  catalog,
  tariffs,
  appliances,
  setAppliances,
  countryCode,
  setCountryCode,
  month,
  setMonth,
  year,
  setYear,
  useCustomRate,
  setUseCustomRate,
  customPricePerKwh,
  setCustomPricePerKwh,
  customVatPercent,
  setCustomVatPercent,
  customFixedFee,
  setCustomFixedFee,
  customCurrencyCode,
  setCustomCurrencyCode,
  onCalculated,
}) => {
  const t = getT(lang);
  const selectedTariff = tariffs.find((tf) => tf.countryCode === countryCode) || tariffs[0] || null;
  const maxDays = getMaxDaysInMonth(month, year);

  // Quick-add or Custom Appliance draft state
  const [showCustomForm, setShowCustomForm] = useState(false);
  const [customName, setCustomName] = useState('');
  const [customWatts, setCustomWatts] = useState('1000');
  const [customQty, setCustomQty] = useState('1');
  const [customHours, setCustomHours] = useState('4');
  const [customDays, setCustomDays] = useState('25');

  // Inline Edit state
  const [editingId, setEditingId] = useState<string | null>(null);
  const [editDraft, setEditDraft] = useState<{
    name: string;
    watts: string;
    quantity: string;
    hoursPerDay: string;
    daysPerMonth: string;
  } | null>(null);

  const [submitting, setSubmitting] = useState(false);
  const [backendErrors, setBackendErrors] = useState<ValidationError[]>([]);
  const [networkErr, setNetworkErr] = useState('');

  const handleAddFromCatalog = (item: CatalogAppliance) => {
    const name = lang === 'ar' ? item.nameAr : item.nameEn;
    const defaultHours = item.slug === 'refrigerator' ? 24 : item.slug === 'lighting' ? 6 : 4;
    const defaultDays = item.slug === 'refrigerator' ? maxDays : Math.min(25, maxDays);
    const entry: ApplianceInput = {
      id: `${item.slug}-${Date.now()}-${Math.random().toString(36).slice(2, 6)}`,
      name,
      watts: item.defaultWatts,
      quantity: 1,
      hoursPerDay: defaultHours,
      daysPerMonth: defaultDays,
      isCustom: false,
    };
    setAppliances((prev) => [...prev, entry]);
    setBackendErrors([]);
  };

  const handleAddCustom = (e: React.FormEvent) => {
    e.preventDefault();
    const entry: ApplianceInput = {
      id: `custom-${Date.now()}-${Math.random().toString(36).slice(2, 6)}`,
      name: customName,
      watts: Number(customWatts),
      quantity: Number(customQty),
      hoursPerDay: Number(customHours),
      daysPerMonth: Number(customDays),
      isCustom: true,
    };
    setAppliances((prev) => [...prev, entry]);
    setCustomName('');
    setShowCustomForm(false);
    setBackendErrors([]);
  };

  const startEditing = (app: ApplianceInput) => {
    setEditingId(app.id);
    setEditDraft({
      name: app.name,
      watts: String(app.watts),
      quantity: String(app.quantity),
      hoursPerDay: String(app.hoursPerDay),
      daysPerMonth: String(app.daysPerMonth),
    });
  };

  const saveEdit = () => {
    if (!editingId || !editDraft) return;
    setAppliances((prev) =>
      prev.map((item) =>
        item.id === editingId
          ? {
              ...item,
              name: editDraft.name,
              watts: Number(editDraft.watts),
              quantity: Number(editDraft.quantity),
              hoursPerDay: Number(editDraft.hoursPerDay),
              daysPerMonth: Number(editDraft.daysPerMonth),
            }
          : item
      )
    );
    setEditingId(null);
    setEditDraft(null);
    setBackendErrors([]);
  };

  const removeAppliance = (id: string) => {
    setAppliances((prev) => prev.filter((a) => a.id !== id));
    if (editingId === id) {
      setEditingId(null);
      setEditDraft(null);
    }
    setBackendErrors([]);
  };

  const loadSampleHome = () => {
    const sample: ApplianceInput[] = [
      {
        id: 'sample-ac',
        name: lang === 'ar' ? 'مكيف هواء' : 'Air Conditioner',
        watts: 1500,
        quantity: 2,
        hoursPerDay: 6,
        daysPerMonth: Math.min(25, maxDays),
        isCustom: false,
      },
      {
        id: 'sample-fridge',
        name: lang === 'ar' ? 'ثلاجة' : 'Refrigerator',
        watts: 150,
        quantity: 1,
        hoursPerDay: 24,
        daysPerMonth: maxDays,
        isCustom: false,
      },
      {
        id: 'sample-washer',
        name: lang === 'ar' ? 'غسالة ملابس' : 'Washing Machine',
        watts: 500,
        quantity: 1,
        hoursPerDay: 1.5,
        daysPerMonth: Math.min(20, maxDays),
        isCustom: false,
      },
      {
        id: 'sample-lights',
        name: lang === 'ar' ? 'إضاءة (مصابيح)' : 'Lighting',
        watts: 15,
        quantity: 10,
        hoursPerDay: 6,
        daysPerMonth: maxDays,
        isCustom: false,
      },
    ];
    setAppliances(sample);
    setBackendErrors([]);
  };

  const handleCalculate = async () => {
    setSubmitting(true);
    setBackendErrors([]);
    setNetworkErr('');

    try {
      const response = await fetch('/api/calculate', {
        method: 'POST',
        headers: {
          'Content-Type': 'application/json',
          'X-Requested-With': 'XMLHttpRequest',
        },
        body: JSON.stringify({
          countryCode,
          month,
          year,
          useCustomRate,
          customPricePerKwh: Number(customPricePerKwh) || 0,
          customVatPercent: Number(customVatPercent) || 0,
          customFixedFee: Number(customFixedFee) || 0,
          customCurrencyCode: customCurrencyCode || (selectedTariff?.currencyCode ?? 'USD'),
          appliances: appliances.map((a) => ({
            id: a.id,
            name: a.name,
            watts: Number.isFinite(a.watts) ? a.watts : -1,
            quantity: Number.isInteger(a.quantity) ? a.quantity : 0,
            hoursPerDay: Number.isFinite(a.hoursPerDay) ? a.hoursPerDay : -1,
            daysPerMonth: Number.isInteger(a.daysPerMonth) ? a.daysPerMonth : 0,
            isCustom: a.isCustom,
          })),
        }),
      });

      const data = (await response.json()) as CalculationResults;
      if (!response.ok || !data.ok) {
        setBackendErrors(data.errors || []);
      } else {
        onCalculated(data);
      }
    } catch {
      setNetworkErr(t.calc.networkError);
    } finally {
      setSubmitting(false);
    }
  };

  return (
    <div className="max-w-6xl mx-auto px-4 sm:px-6 lg:px-8 py-10 space-y-8">
      <div>
        <h1 className="text-2xl sm:text-3xl font-bold text-[#0A192F]">{t.calc.title}</h1>
        <p className="text-sm sm:text-base text-slate-600 mt-1.5">{t.calc.subtitle}</p>
      </div>

      {/* Step 1: Country, Month & Tariff */}
      <section className="bg-white border border-slate-200 rounded-xl p-6 space-y-6">
        <div className="flex flex-wrap items-center justify-between gap-3">
          <h2 className="text-lg font-semibold text-[#0A192F]">{t.calc.stepCountry}</h2>
          <span className="text-xs font-medium text-slate-600">
            {useCustomRate ? t.calc.customBadge : t.calc.verifiedBadge}
          </span>
        </div>

        <div className="grid grid-cols-1 md:grid-cols-3 gap-4">
          <div>
            <label className="block text-xs font-semibold text-slate-700 mb-1.5">
              {t.calc.countryLabel}
            </label>
            <select
              value={countryCode}
              onChange={(e) => {
                const code = e.target.value;
                setCountryCode(code);
                const found = tariffs.find((tf) => tf.countryCode === code);
                if (found) {
                  setCustomCurrencyCode(found.currencyCode);
                  if (!found.hasVerifiedTariff) {
                    setUseCustomRate(true);
                  } else {
                    setUseCustomRate(false);
                  }
                }
              }}
              className="w-full h-11 px-3 rounded-lg border border-slate-300 bg-white text-sm text-[#0A192F] focus:outline-none focus:border-[#0284C7]"
            >
              {tariffs.map((tf) => (
                <option key={tf.countryCode} value={tf.countryCode}>
                  {lang === 'ar' ? tf.countryNameAr : tf.countryNameEn} ({tf.currencyCode})
                </option>
              ))}
            </select>
          </div>

          <div>
            <label className="block text-xs font-semibold text-slate-700 mb-1.5">
              {t.calc.monthLabel}
            </label>
            <select
              value={month}
              onChange={(e) => setMonth(Number(e.target.value))}
              className="w-full h-11 px-3 rounded-lg border border-slate-300 bg-white text-sm text-[#0A192F] focus:outline-none focus:border-[#0284C7]"
            >
              {t.calc.months.map((mName, idx) => (
                <option key={mName} value={idx + 1}>
                  {mName}
                </option>
              ))}
            </select>
          </div>

          <div>
            <label className="block text-xs font-semibold text-slate-700 mb-1.5">
              {t.calc.yearLabel}
            </label>
            <input
              type="number"
              min={2020}
              max={2035}
              value={year}
              onChange={(e) => setYear(Number(e.target.value) || 2026)}
              className="w-full h-11 px-3 rounded-lg border border-slate-300 bg-white text-sm font-num text-[#0A192F] focus:outline-none focus:border-[#0284C7]"
            />
          </div>
        </div>

        <p className="text-xs text-slate-600">
          {t.calc.daysLimitNote}{' '}
          <span className="font-num font-semibold text-[#0A192F]">
            {maxDays} {t.calc.daysWord}
          </span>
        </p>

        {/* Custom Price Mode Toggle */}
        <div className="pt-4 border-t border-slate-100">
          <label className="inline-flex items-center gap-3 cursor-pointer select-none">
            <input
              type="checkbox"
              checked={useCustomRate}
              onChange={(e) => setUseCustomRate(e.target.checked)}
              className="w-4 h-4 accent-[#0A192F] rounded cursor-pointer"
            />
            <span className="text-sm font-medium text-[#0A192F]">{t.calc.customToggle}</span>
          </label>

          {selectedTariff && !selectedTariff.hasVerifiedTariff && (
            <p className="mt-2 text-xs text-amber-800 bg-amber-50 border border-amber-200 rounded-lg px-3 py-2">
              {lang === 'ar' ? selectedTariff.noteAr : selectedTariff.noteEn}
            </p>
          )}

          {useCustomRate ? (
            <div className="grid grid-cols-1 sm:grid-cols-2 lg:grid-cols-4 gap-4 mt-4 p-4 rounded-lg bg-slate-50 border border-slate-200">
              <div>
                <label className="block text-xs font-medium text-slate-700 mb-1">
                  {t.calc.customCurrency}
                </label>
                <input
                  type="text"
                  value={customCurrencyCode}
                  onChange={(e) => setCustomCurrencyCode(e.target.value.toUpperCase())}
                  maxLength={8}
                  className="w-full h-10 px-3 rounded-lg border border-slate-300 bg-white text-sm font-num"
                />
              </div>
              <div>
                <label className="block text-xs font-medium text-slate-700 mb-1">
                  {t.calc.customPrice}
                </label>
                <input
                  type="number"
                  step="any"
                  min="0.0001"
                  value={customPricePerKwh}
                  onChange={(e) => setCustomPricePerKwh(e.target.value)}
                  className="w-full h-10 px-3 rounded-lg border border-slate-300 bg-white text-sm font-num"
                />
              </div>
              <div>
                <label className="block text-xs font-medium text-slate-700 mb-1">
                  {t.calc.customVat}
                </label>
                <input
                  type="number"
                  step="any"
                  min="0"
                  max="100"
                  value={customVatPercent}
                  onChange={(e) => setCustomVatPercent(e.target.value)}
                  className="w-full h-10 px-3 rounded-lg border border-slate-300 bg-white text-sm font-num"
                />
              </div>
              <div>
                <label className="block text-xs font-medium text-slate-700 mb-1">
                  {t.calc.customFixed}
                </label>
                <input
                  type="number"
                  step="any"
                  min="0"
                  value={customFixedFee}
                  onChange={(e) => setCustomFixedFee(e.target.value)}
                  className="w-full h-10 px-3 rounded-lg border border-slate-300 bg-white text-sm font-num"
                />
              </div>
            </div>
          ) : (
            selectedTariff && selectedTariff.hasVerifiedTariff && (
              <div className="mt-4 p-4 rounded-lg bg-slate-50 border border-slate-200 space-y-3">
                <div className="flex flex-wrap items-center gap-x-4 gap-y-1 text-xs text-slate-600">
                  <span className="break-all">
                    <strong className="text-[#0A192F]">{t.calc.tariffSource}:</strong>{' '}
                    {selectedTariff.source}
                  </span>
                  <span aria-hidden="true">·</span>
                  <span>
                    <strong className="text-[#0A192F]">{t.calc.effectiveDate}:</strong>{' '}
                    <span className="font-num">{selectedTariff.effectiveDate}</span>
                  </span>
                  <span aria-hidden="true">·</span>
                  <span>
                    <strong className="text-[#0A192F]">{t.calc.vatLabel}:</strong>{' '}
                    <span className="font-num">{(selectedTariff.vatRate * 100).toFixed(0)}%</span>
                  </span>
                </div>
                <p className="text-xs text-slate-600 leading-relaxed">
                  <strong className="text-[#0A192F]">{t.calc.assumptionsLabel}:</strong>{' '}
                  {lang === 'ar' ? selectedTariff.noteAr : selectedTariff.noteEn}
                </p>
                <div className="pt-2">
                  <p className="text-xs font-semibold text-[#0A192F] mb-2">{t.calc.bandsTitle}</p>
                  <div className="flex flex-wrap gap-2">
                    {selectedTariff.bands.map((b) => {
                      const lastBlock = b.blocks[b.blocks.length - 1];
                      const bandLabel = b.maxKwh === null
                        ? (lang === 'ar' ? 'أعلى شريحة' : 'Upper tier')
                        : (lang === 'ar' ? `حتى ${b.maxKwh} ك.و.س` : `Up to ${b.maxKwh} kWh`);
                      return (
                        <div
                          key={b.order}
                          className="text-xs bg-white border border-slate-200 rounded-md px-2.5 py-1.5 text-slate-700"
                        >
                          <span className="font-medium text-[#0A192F]">{bandLabel}</span>
                          {lastBlock && (
                            <>
                              <span className="mx-1.5 text-slate-400">·</span>
                              <span className="font-num font-semibold text-[#0284C7]">
                                {lastBlock.rate} {selectedTariff.currencyCode}/kWh
                              </span>
                            </>
                          )}
                          {b.fee > 0 && (
                            <span className="ms-1.5 text-slate-500 font-num">
                              (+{b.fee} {selectedTariff.currencyCode})
                            </span>
                          )}
                        </div>
                      );
                    })}
                  </div>
                </div>
              </div>
            )
          )}
        </div>
      </section>

      {/* Step 2: Predefined 15-Appliance Catalog + Custom Form */}
      <section className="bg-white border border-slate-200 rounded-xl p-6 space-y-5">
        <div className="flex flex-wrap items-center justify-between gap-3">
          <h2 className="text-lg font-semibold text-[#0A192F]">{t.calc.stepCatalog}</h2>
          <button
            type="button"
            onClick={() => setShowCustomForm((v) => !v)}
            className="inline-flex items-center gap-2 text-sm font-medium text-[#0A192F] bg-[#E0F2FE] hover:bg-[#BAE6FD] px-4 py-2 rounded-lg transition-colors whitespace-nowrap shrink-0 cursor-pointer"
          >
            <Plus className="w-4 h-4" />
            <span>{showCustomForm ? t.calc.hideCustomAppliance : t.calc.customApplianceToggle}</span>
          </button>
        </div>

        <div className="grid grid-cols-2 sm:grid-cols-3 lg:grid-cols-5 gap-3">
          {catalog.map((item) => (
            <button
              key={item.id}
              type="button"
              onClick={() => handleAddFromCatalog(item)}
              className="text-start p-3 rounded-lg border border-slate-200 hover:border-[#0284C7] hover:bg-[#F0F9FF] transition-colors cursor-pointer group"
            >
              <div className="flex items-center justify-between gap-2">
                <span className="text-sm font-semibold text-[#0A192F] truncate">
                  {lang === 'ar' ? item.nameAr : item.nameEn}
                </span>
                <Plus className="w-3.5 h-3.5 text-[#0284C7] shrink-0 opacity-70 group-hover:opacity-100" />
              </div>
              <p className="text-xs text-slate-500 mt-1 font-num">
                {item.defaultWatts} W
              </p>
            </button>
          ))}
        </div>

        {showCustomForm && (
          <form
            onSubmit={handleAddCustom}
            className="p-5 rounded-lg bg-slate-50 border border-slate-200 space-y-4"
          >
            <div className="grid grid-cols-1 sm:grid-cols-2 lg:grid-cols-5 gap-3">
              <div className="lg:col-span-2">
                <label className="block text-xs font-medium text-slate-700 mb-1">
                  {t.calc.applianceName}
                </label>
                <input
                  type="text"
                  required
                  value={customName}
                  onChange={(e) => setCustomName(e.target.value)}
                  placeholder={lang === 'ar' ? 'مثال: غلاية مياه' : 'e.g., Electric Kettle'}
                  className="w-full h-10 px-3 rounded-lg border border-slate-300 bg-white text-sm"
                />
              </div>
              <div>
                <label className="block text-xs font-medium text-slate-700 mb-1">
                  {t.calc.watts}
                </label>
                <input
                  type="number"
                  step="any"
                  required
                  value={customWatts}
                  onChange={(e) => setCustomWatts(e.target.value)}
                  className="w-full h-10 px-3 rounded-lg border border-slate-300 bg-white text-sm font-num"
                />
              </div>
              <div>
                <label className="block text-xs font-medium text-slate-700 mb-1">
                  {t.calc.quantity}
                </label>
                <input
                  type="number"
                  step="1"
                  required
                  value={customQty}
                  onChange={(e) => setCustomQty(e.target.value)}
                  className="w-full h-10 px-3 rounded-lg border border-slate-300 bg-white text-sm font-num"
                />
              </div>
              <div className="grid grid-cols-2 gap-2">
                <div>
                  <label className="block text-xs font-medium text-slate-700 mb-1">
                    {t.calc.hoursPerDay}
                  </label>
                  <input
                    type="number"
                    step="any"
                    required
                    value={customHours}
                    onChange={(e) => setCustomHours(e.target.value)}
                    className="w-full h-10 px-2.5 rounded-lg border border-slate-300 bg-white text-sm font-num"
                  />
                </div>
                <div>
                  <label className="block text-xs font-medium text-slate-700 mb-1">
                    {t.calc.daysPerMonth}
                  </label>
                  <input
                    type="number"
                    step="1"
                    required
                    value={customDays}
                    onChange={(e) => setCustomDays(e.target.value)}
                    className="w-full h-10 px-2.5 rounded-lg border border-slate-300 bg-white text-sm font-num"
                  />
                </div>
              </div>
            </div>
            <div className="flex items-center gap-3">
              <button
                type="submit"
                className="inline-flex items-center gap-2 bg-[#0A192F] hover:bg-[#112240] text-white text-sm font-medium px-4 py-2 rounded-lg transition-colors cursor-pointer"
              >
                <Plus className="w-4 h-4 text-[#7DD3FC]" />
                <span>{t.calc.addCustomBtn}</span>
              </button>
              <button
                type="button"
                onClick={() => setShowCustomForm(false)}
                className="text-sm text-slate-600 hover:text-[#0A192F] px-3 py-2 cursor-pointer"
              >
                {t.calc.cancelBtn}
              </button>
            </div>
          </form>
        )}
      </section>

      {/* Step 3: Appliance Review List & Submit */}
      <section className="bg-white border border-slate-200 rounded-xl p-6 space-y-5">
        <div className="flex flex-wrap items-center justify-between gap-3">
          <h2 className="text-lg font-semibold text-[#0A192F]">
            {t.calc.stepList} ({appliances.length})
          </h2>
          <div className="flex flex-wrap items-center gap-2">
            <button
              type="button"
              onClick={loadSampleHome}
              className="inline-flex items-center gap-1.5 text-xs font-medium text-[#0A192F] border border-slate-300 hover:border-[#0284C7] px-3 py-2 rounded-lg transition-colors cursor-pointer whitespace-nowrap"
            >
              <Sparkles className="w-3.5 h-3.5 text-[#0284C7]" />
              <span>{t.calc.loadSample}</span>
            </button>
            {appliances.length > 0 && (
              <button
                type="button"
                onClick={() => {
                  setAppliances([]);
                  setBackendErrors([]);
                }}
                className="inline-flex items-center gap-1.5 text-xs font-medium text-slate-600 hover:text-red-700 border border-slate-200 px-3 py-2 rounded-lg transition-colors cursor-pointer whitespace-nowrap"
              >
                <RotateCcw className="w-3.5 h-3.5" />
                <span>{t.calc.clearAll}</span>
              </button>
            )}
          </div>
        </div>

        {appliances.length === 0 ? (
          <div className="text-center py-10 px-4 border border-dashed border-slate-300 rounded-lg bg-slate-50/50">
            <p className="text-sm text-slate-600">{t.calc.emptyList}</p>
          </div>
        ) : (
          <div className="space-y-3">
            {appliances.map((app) => {
              const isEditing = editingId === app.id && editDraft !== null;
              if (isEditing && editDraft) {
                return (
                  <div
                    key={app.id}
                    className="p-4 rounded-lg border border-[#0284C7] bg-[#F0F9FF]/40 space-y-3"
                  >
                    <div className="grid grid-cols-1 sm:grid-cols-2 lg:grid-cols-5 gap-3">
                      <div>
                        <label className="block text-xs font-medium text-slate-700 mb-1">
                          {t.calc.applianceName}
                        </label>
                        <input
                          type="text"
                          value={editDraft.name}
                          onChange={(e) => setEditDraft({ ...editDraft, name: e.target.value })}
                          className="w-full h-9 px-2.5 rounded border border-slate-300 bg-white text-sm"
                        />
                      </div>
                      <div>
                        <label className="block text-xs font-medium text-slate-700 mb-1">
                          {t.calc.watts}
                        </label>
                        <input
                          type="number"
                          step="any"
                          value={editDraft.watts}
                          onChange={(e) => setEditDraft({ ...editDraft, watts: e.target.value })}
                          className="w-full h-9 px-2.5 rounded border border-slate-300 bg-white text-sm font-num"
                        />
                      </div>
                      <div>
                        <label className="block text-xs font-medium text-slate-700 mb-1">
                          {t.calc.quantity}
                        </label>
                        <input
                          type="number"
                          step="1"
                          value={editDraft.quantity}
                          onChange={(e) => setEditDraft({ ...editDraft, quantity: e.target.value })}
                          className="w-full h-9 px-2.5 rounded border border-slate-300 bg-white text-sm font-num"
                        />
                      </div>
                      <div>
                        <label className="block text-xs font-medium text-slate-700 mb-1">
                          {t.calc.hoursPerDay}
                        </label>
                        <input
                          type="number"
                          step="any"
                          value={editDraft.hoursPerDay}
                          onChange={(e) => setEditDraft({ ...editDraft, hoursPerDay: e.target.value })}
                          className="w-full h-9 px-2.5 rounded border border-slate-300 bg-white text-sm font-num"
                        />
                      </div>
                      <div>
                        <label className="block text-xs font-medium text-slate-700 mb-1">
                          {t.calc.daysPerMonth}
                        </label>
                        <input
                          type="number"
                          step="1"
                          value={editDraft.daysPerMonth}
                          onChange={(e) => setEditDraft({ ...editDraft, daysPerMonth: e.target.value })}
                          className="w-full h-9 px-2.5 rounded border border-slate-300 bg-white text-sm font-num"
                        />
                      </div>
                    </div>
                    <div className="flex items-center gap-2">
                      <button
                        type="button"
                        onClick={saveEdit}
                        className="inline-flex items-center gap-1.5 bg-[#0A192F] text-white text-xs font-medium px-3.5 py-2 rounded-lg cursor-pointer"
                      >
                        <Check className="w-3.5 h-3.5 text-[#7DD3FC]" />
                        <span>{t.calc.editSaveBtn}</span>
                      </button>
                      <button
                        type="button"
                        onClick={() => {
                          setEditingId(null);
                          setEditDraft(null);
                        }}
                        className="text-xs text-slate-600 hover:text-[#0A192F] px-3 py-2 cursor-pointer"
                      >
                        {t.calc.cancelBtn}
                      </button>
                    </div>
                  </div>
                );
              }

              return (
                <div
                  key={app.id}
                  className="flex flex-col sm:flex-row sm:items-center justify-between gap-4 p-4 rounded-lg border border-slate-200 hover:border-slate-300 transition-colors"
                >
                  <div className="min-w-0">
                    <p className="text-sm font-semibold text-[#0A192F] truncate">{app.name}</p>
                    <p className="text-xs text-slate-600 mt-1 font-num flex flex-wrap items-center gap-x-2 gap-y-1">
                      <span>{app.watts} W</span>
                      <span aria-hidden="true">·</span>
                      <span>
                        {t.calc.quantity}: {app.quantity}
                      </span>
                      <span aria-hidden="true">·</span>
                      <span>
                        {app.hoursPerDay} h/{lang === 'ar' ? 'يوم' : 'day'}
                      </span>
                      <span aria-hidden="true">·</span>
                      <span>
                        {app.daysPerMonth} {t.calc.daysWord}
                      </span>
                    </p>
                  </div>
                  <div className="flex items-center gap-2 shrink-0">
                    <button
                      type="button"
                      onClick={() => startEditing(app)}
                      className="inline-flex items-center gap-1.5 text-xs font-medium text-[#0A192F] border border-slate-200 hover:border-[#0284C7] px-3 py-2 rounded-lg transition-colors cursor-pointer"
                    >
                      <Pencil className="w-3.5 h-3.5" />
                      <span>{t.calc.editBtn}</span>
                    </button>
                    <button
                      type="button"
                      onClick={() => removeAppliance(app.id)}
                      className="inline-flex items-center gap-1.5 text-xs font-medium text-red-700 border border-red-200 hover:bg-red-50 px-3 py-2 rounded-lg transition-colors cursor-pointer"
                    >
                      <Trash2 className="w-3.5 h-3.5" />
                      <span>{t.calc.removeBtn}</span>
                    </button>
                  </div>
                </div>
              );
            })}
          </div>
        )}

        {/* Backend Validation Errors */}
        {(backendErrors.length > 0 || networkErr) && (
          <div className="p-4 rounded-lg border border-red-200 bg-red-50 text-red-900 space-y-2">
            <div className="flex items-center gap-2 font-semibold text-sm">
              <AlertCircle className="w-4 h-4 text-red-700 shrink-0" />
              <span>{t.calc.validationTitle}</span>
            </div>
            {networkErr && <p className="text-sm">{networkErr}</p>}
            {backendErrors.length > 0 && (
              <ul className="list-disc list-inside text-sm space-y-1">
                {backendErrors.map((err, idx) => (
                  <li key={`${err.code}-${idx}`}>
                    {lang === 'ar' ? err.messageAr : err.messageEn}
                  </li>
                ))}
              </ul>
            )}
          </div>
        )}

        <div className="pt-2 flex flex-col sm:flex-row sm:items-center justify-between gap-4">
          <p className="text-xs text-slate-500">{t.calc.previewKwhNote}</p>
          <button
            type="button"
            disabled={submitting}
            onClick={handleCalculate}
            className="inline-flex items-center justify-center gap-2.5 bg-[#0A192F] hover:bg-[#112240] disabled:opacity-60 text-white font-semibold text-sm px-6 py-3 rounded-lg transition-colors whitespace-nowrap shrink-0 cursor-pointer"
          >
            <Calculator className="w-4 h-4 text-[#7DD3FC]" />
            <span>{submitting ? t.calc.calculating : t.calc.calculateBtn}</span>
          </button>
        </div>
      </section>
    </div>
  );
};

import { useEffect, useState } from 'react';
import { Menu, X } from 'lucide-react';
import { getT } from './i18n';
import type {
  ApplianceInput,
  CalculationResults,
  CatalogAppliance,
  Lang,
  PageTab,
  TariffInfo,
} from './types';
import { HomeView } from './components/HomeView';
import { CalculatorView } from './components/CalculatorView';
import { ResultsView } from './components/ResultsView';

export default function App() {
  const [lang, setLang] = useState<Lang>('en');
  const [tab, setTab] = useState<PageTab>('home');
  const [mobileMenuOpen, setMobileMenuOpen] = useState(false);

  const [catalog, setCatalog] = useState<CatalogAppliance[]>([]);
  const [tariffs, setTariffs] = useState<TariffInfo[]>([]);

  const [countryCode, setCountryCode] = useState('EG');
  const [month, setMonth] = useState<number>(new Date().getMonth() + 1);
  const [year, setYear] = useState<number>(new Date().getFullYear());
  const [useCustomRate, setUseCustomRate] = useState(false);
  const [customPricePerKwh, setCustomPricePerKwh] = useState('1.50');
  const [customVatPercent, setCustomVatPercent] = useState('0');
  const [customFixedFee, setCustomFixedFee] = useState('0');
  const [customCurrencyCode, setCustomCurrencyCode] = useState('EGP');

  const [appliances, setAppliances] = useState<ApplianceInput[]>([]);
  const [results, setResults] = useState<CalculationResults | null>(null);

  const t = getT(lang);

  useEffect(() => {
    document.documentElement.lang = lang;
    document.documentElement.dir = lang === 'ar' ? 'rtl' : 'ltr';
  }, [lang]);

  useEffect(() => {
    let cancelled = false;
    async function loadInitialData() {
      try {
        const [catRes, tarRes] = await Promise.all([fetch('/api/catalog'), fetch('/api/tariffs')]);
        if (catRes.ok) {
          const catData = await catRes.json();
          if (!cancelled && Array.isArray(catData.appliances)) {
            setCatalog(catData.appliances);
          }
        }
        if (tarRes.ok) {
          const tarData = await tarRes.json();
          if (!cancelled && Array.isArray(tarData.tariffs)) {
            setTariffs(tarData.tariffs);
          }
        }
      } catch {
        // Handled cleanly if backend is restarting
      }
    }
    loadInitialData();
    return () => {
      cancelled = true;
    };
  }, []);

  const navigate = (nextTab: PageTab) => {
    setTab(nextTab);
    setMobileMenuOpen(false);
    window.scrollTo({ top: 0, behavior: 'smooth' });
  };

  const toggleLanguage = () => {
    setLang((prev) => (prev === 'en' ? 'ar' : 'en'));
  };

  const navItems: { id: PageTab; label: string }[] = [
    { id: 'home', label: t.nav.home },
    { id: 'calculator', label: t.nav.calculator },
    { id: 'results', label: t.nav.results },
  ];

  return (
    <div className="min-h-screen flex flex-col bg-white text-[#0A192F]">
      {/* Strict 3-Zone Top Bar */}
      <header className="sticky top-0 z-40 bg-white/95 backdrop-blur border-b border-slate-200">
        <div className="max-w-6xl mx-auto px-4 sm:px-6 lg:px-8 h-16 flex items-center justify-between gap-8">
          {/* Zone 1: Single-line Brand Wordmark (Always English LTR) */}
          <button
            type="button"
            dir="ltr"
            onClick={() => navigate('home')}
            className="text-sm sm:text-lg font-bold tracking-tight text-[#0A192F] whitespace-nowrap truncate max-w-[195px] sm:max-w-none cursor-pointer"
          >
            {t.brandName}
          </button>

          {/* Zone 2: 3 single-line text nav links */}
          <nav className="hidden md:flex items-center gap-6 text-sm font-medium text-slate-600">
            {navItems.map((item) => {
              const active = tab === item.id;
              return (
                <button
                  key={item.id}
                  type="button"
                  onClick={() => navigate(item.id)}
                  className={`py-1 whitespace-nowrap shrink-0 transition-colors cursor-pointer border-b-2 ${
                    active
                      ? 'text-[#0A192F] border-[#0284C7] font-semibold'
                      : 'border-transparent hover:text-[#0A192F]'
                  }`}
                >
                  {item.label}
                </button>
              );
            })}
          </nav>

          {/* Zone 3: Primary Action (Language Switcher) + Mobile Menu Toggle */}
          <div className="flex items-center gap-2 shrink-0">
            <button
              type="button"
              onClick={toggleLanguage}
              className="px-4 py-2 text-xs font-semibold text-white bg-[#0A192F] hover:bg-[#112240] rounded-lg transition-colors whitespace-nowrap shrink-0 cursor-pointer"
            >
              {t.langSwitchLabel}
            </button>
            <button
              type="button"
              onClick={() => setMobileMenuOpen((v) => !v)}
              aria-label="Toggle Menu"
              className="md:hidden p-2 rounded-lg border border-slate-200 text-[#0A192F] cursor-pointer"
            >
              {mobileMenuOpen ? <X className="w-5 h-5" /> : <Menu className="w-5 h-5" />}
            </button>
          </div>
        </div>

        {/* Mobile Drawer */}
        {mobileMenuOpen && (
          <div className="md:hidden border-t border-slate-200 bg-white px-4 py-3 space-y-1">
            {navItems.map((item) => (
              <button
                key={item.id}
                type="button"
                onClick={() => navigate(item.id)}
                className={`block w-full text-start px-3 py-2.5 rounded-lg text-sm font-medium cursor-pointer ${
                  tab === item.id
                    ? 'bg-[#E0F2FE] text-[#0A192F] font-semibold'
                    : 'text-slate-700 hover:bg-slate-50'
                }`}
              >
                {item.label}
              </button>
            ))}
          </div>
        )}
      </header>

      {/* Main Content */}
      <main className="flex-1">
        {tab === 'home' && <HomeView lang={lang} onNavigate={navigate} />}
        {tab === 'calculator' && (
          <CalculatorView
            lang={lang}
            catalog={catalog}
            tariffs={tariffs}
            appliances={appliances}
            setAppliances={setAppliances}
            countryCode={countryCode}
            setCountryCode={setCountryCode}
            month={month}
            setMonth={setMonth}
            year={year}
            setYear={setYear}
            useCustomRate={useCustomRate}
            setUseCustomRate={setUseCustomRate}
            customPricePerKwh={customPricePerKwh}
            setCustomPricePerKwh={setCustomPricePerKwh}
            customVatPercent={customVatPercent}
            setCustomVatPercent={setCustomVatPercent}
            customFixedFee={customFixedFee}
            setCustomFixedFee={setCustomFixedFee}
            customCurrencyCode={customCurrencyCode}
            setCustomCurrencyCode={setCustomCurrencyCode}
            onCalculated={(res) => {
              setResults(res);
              navigate('results');
            }}
          />
        )}
        {tab === 'results' && <ResultsView lang={lang} results={results} onNavigate={navigate} />}
      </main>

      {/* Quiet Footer (Bottom phrases always English LTR) */}
      <footer className="border-t border-slate-200 bg-slate-50/70">
        <div className="max-w-6xl mx-auto px-4 sm:px-6 lg:px-8 py-6 flex flex-col sm:flex-row items-center justify-between gap-3 text-xs text-slate-600">
          <p dir="ltr">{t.footer.rights}</p>
          <p dir="ltr" className="text-[#0A192F] font-medium border-b border-[#F9D5E5] pb-0.5">
            {t.footer.creator}
          </p>
        </div>
      </footer>
    </div>
  );
}

import React, { useState } from 'react';
import { ArrowRight, ArrowLeft, Download, PlayCircle, ShieldCheck, BarChart3, Globe, Cpu } from 'lucide-react';
import { getT } from '../i18n';
import type { Lang, PageTab } from '../types';

const INTRO_VIDEO_URL = '/assets/aistudio/WhatsApp_Video_2026-12-16_at_6.09.56_PM_a0053d02.mp4';

interface HomeViewProps {
  lang: Lang;
  onNavigate: (tab: PageTab) => void;
}

export const HomeView: React.FC<HomeViewProps> = ({ lang, onNavigate }) => {
  const t = getT(lang);
  const isRtl = lang === 'ar';
  const ArrowIcon = isRtl ? ArrowLeft : ArrowRight;
  const [heroImgOk, setHeroImgOk] = useState(true);
  const [emblemImgOk, setEmblemImgOk] = useState(true);

  const scrollToIntroVideo = () => {
    const el = document.getElementById('intro-video-section');
    if (el) el.scrollIntoView({ behavior: 'smooth' });
  };

  return (
    <div className="space-y-16 pb-12">
      {/* 1. Hero Section */}
      <section className="bg-[#0A192F] text-white border-b border-[#1E3A8A]/40">
        <div className="max-w-6xl mx-auto px-4 sm:px-6 lg:px-8 py-12 lg:py-16">
          <div className="grid grid-cols-1 lg:grid-cols-12 gap-10 items-stretch">
            <div className="lg:col-span-7 flex flex-col justify-center">
              <p className="text-xs sm:text-sm font-medium text-[#7DD3FC] tracking-wide mb-3">
                {t.hero.eyebrow} · {t.tagline}
              </p>
              <h1 className="headline-balance text-3xl sm:text-4xl lg:text-[2.75rem] font-bold leading-tight text-white mb-5">
                {t.hero.title}
              </h1>
              <p className="text-base sm:text-lg text-slate-300 leading-relaxed max-w-2xl mb-8">
                {t.hero.subtitle}
              </p>
              <div className="flex flex-wrap items-center gap-4">
                <button
                  type="button"
                  onClick={() => onNavigate('calculator')}
                  className="inline-flex items-center gap-2.5 bg-[#7DD3FC] hover:bg-[#BAE6FD] text-[#0A192F] font-semibold px-6 py-3 rounded-lg transition-colors whitespace-nowrap shrink-0 cursor-pointer"
                >
                  <span>{t.hero.ctaPrimary}</span>
                  <ArrowIcon className="w-4 h-4" />
                </button>
                <button
                  type="button"
                  onClick={scrollToIntroVideo}
                  className="inline-flex items-center gap-2 border border-slate-600 hover:border-[#7DD3FC] text-white font-medium px-5 py-3 rounded-lg transition-colors whitespace-nowrap shrink-0 cursor-pointer"
                >
                  <PlayCircle className="w-4 h-4 text-[#7DD3FC]" />
                  <span>{t.hero.ctaSecondary}</span>
                </button>
              </div>
            </div>

            <div className="lg:col-span-5 flex items-stretch">
              <div className="w-full rounded-xl overflow-hidden border border-[#1E3A8A]/60 bg-[#112240] min-h-[260px]">
                {heroImgOk ? (
                  <img
                    src="/src/assets/images/hero_smart_energy_1797426972808.jpg"
                    alt={t.brandName}
                    referrerPolicy="no-referrer"
                    onError={() => setHeroImgOk(false)}
                    className="w-full h-full object-cover"
                  />
                ) : (
                  <div className="w-full h-full min-h-[260px] flex flex-col items-center justify-center p-8 text-center bg-gradient-to-br from-[#0A192F] to-[#112240]">
                    <Cpu className="w-12 h-12 text-[#7DD3FC] mb-3" />
                    <p dir="ltr" className="text-lg font-semibold text-white">{t.brandName}</p>
                    <p className="text-sm text-[#7DD3FC] mt-1">{t.tagline}</p>
                  </div>
                )}
              </div>
            </div>
          </div>

          {/* 3-Column Engineering Strip below hero split */}
          <div className="grid grid-cols-1 sm:grid-cols-3 gap-6 mt-12 pt-8 border-t border-slate-800">
            <div>
              <p className="text-sm font-semibold text-[#7DD3FC]">{t.hero.statEngine}</p>
              <p className="text-sm text-slate-300 mt-1">{t.hero.statEngineDesc}</p>
            </div>
            <div>
              <p className="text-sm font-semibold text-[#7DD3FC]">{t.hero.statCountries}</p>
              <p className="text-sm text-slate-300 mt-1">{t.hero.statCountriesDesc}</p>
            </div>
            <div>
              <p className="text-sm font-semibold text-[#7DD3FC]">{t.hero.statBilingual}</p>
              <p className="text-sm text-slate-300 mt-1">{t.hero.statBilingualDesc}</p>
            </div>
          </div>
        </div>
      </section>

      {/* 2. Public Introductory Video Section */}
      <section id="intro-video-section" className="max-w-6xl mx-auto px-4 sm:px-6 lg:px-8">
        <div className="bg-white border border-slate-200 rounded-xl p-6 sm:p-8 space-y-5">
          <div className="flex flex-col md:flex-row md:items-end justify-between gap-4">
            <div>
              <p className="text-xs font-semibold text-[#0284C7] uppercase tracking-wider mb-1.5">
                {t.introVideo.kicker}
              </p>
              <h2 className="text-2xl sm:text-3xl font-bold text-[#0A192F] headline-balance">
                {t.introVideo.title}
              </h2>
              <p className="text-sm sm:text-base text-slate-600 mt-2 max-w-2xl">
                {t.introVideo.subtitle}
              </p>
            </div>
            <a
              href={INTRO_VIDEO_URL}
              download="Electricity_Consumption_Calculator_Intro.mp4"
              className="inline-flex items-center justify-center gap-2 bg-[#0A192F] hover:bg-[#112240] text-white text-sm font-medium px-5 py-2.5 rounded-lg transition-colors whitespace-nowrap shrink-0"
            >
              <Download className="w-4 h-4 text-[#7DD3FC]" />
              <span>{t.introVideo.downloadBtn}</span>
            </a>
          </div>

          <div className="rounded-lg overflow-hidden bg-[#0A192F] border border-slate-200">
            <video
              controls
              playsInline
              preload="metadata"
              className="w-full aspect-video block bg-[#0A192F]"
            >
              <source src={INTRO_VIDEO_URL} type="video/mp4" />
            </video>
          </div>

          <p className="text-xs text-slate-500">{t.introVideo.mobileNote}</p>
        </div>
      </section>

      {/* 3. How It Works */}
      <section className="max-w-6xl mx-auto px-4 sm:px-6 lg:px-8">
        <div className="mb-8">
          <p className="text-xs font-semibold text-[#0284C7] uppercase tracking-wider mb-1.5">
            {t.howItWorks.kicker}
          </p>
          <h2 className="text-2xl sm:text-3xl font-bold text-[#0A192F] headline-balance">
            {t.howItWorks.title}
          </h2>
        </div>

        <div className="grid grid-cols-1 md:grid-cols-3 gap-6">
          {[
            { title: t.howItWorks.step1Title, desc: t.howItWorks.step1Desc },
            { title: t.howItWorks.step2Title, desc: t.howItWorks.step2Desc },
            { title: t.howItWorks.step3Title, desc: t.howItWorks.step3Desc },
          ].map((step) => (
            <div key={step.title} className="bg-slate-50/70 border border-slate-200 rounded-xl p-6">
              <h3 className="text-lg font-semibold text-[#0A192F] mb-2.5">{step.title}</h3>
              <p className="text-sm text-slate-600 leading-relaxed">{step.desc}</p>
            </div>
          ))}
        </div>
      </section>

      {/* 4. Core Features */}
      <section className="max-w-6xl mx-auto px-4 sm:px-6 lg:px-8">
        <div className="mb-8">
          <p className="text-xs font-semibold text-[#0284C7] uppercase tracking-wider mb-1.5">
            {t.features.kicker}
          </p>
          <h2 className="text-2xl sm:text-3xl font-bold text-[#0A192F] headline-balance">
            {t.features.title}
          </h2>
        </div>

        <div className="grid grid-cols-1 md:grid-cols-2 gap-6">
          {[
            { icon: Cpu, title: t.features.f1Title, desc: t.features.f1Desc },
            { icon: Globe, title: t.features.f2Title, desc: t.features.f2Desc },
            { icon: BarChart3, title: t.features.f3Title, desc: t.features.f3Desc },
            { icon: ShieldCheck, title: t.features.f4Title, desc: t.features.f4Desc },
          ].map((item) => {
            const Icon = item.icon;
            return (
              <div key={item.title} className="bg-white border border-slate-200 rounded-xl p-6 flex items-start gap-4">
                <div className="w-10 h-10 rounded-lg bg-[#E0F2FE] text-[#0A192F] flex items-center justify-center shrink-0">
                  <Icon className="w-5 h-5" />
                </div>
                <div>
                  <h3 className="text-base font-semibold text-[#0A192F] mb-1.5">{item.title}</h3>
                  <p className="text-sm text-slate-600 leading-relaxed">{item.desc}</p>
                </div>
              </div>
            );
          })}
        </div>
      </section>

      {/* 5. Creator Identity Card (Navy + Baby Blue + subtle Baby Pink accent) */}
      <section className="max-w-6xl mx-auto px-4 sm:px-6 lg:px-8">
        <div className="bg-[#0A192F] text-white rounded-xl border border-[#F9D5E5]/30 p-6 sm:p-10">
          <div className="flex flex-col md:flex-row items-start md:items-center justify-between gap-8">
            <div className="flex items-start sm:items-center gap-5">
              <div className="w-16 h-16 sm:w-20 sm:h-20 rounded-xl overflow-hidden border border-[#F9D5E5]/60 shrink-0 bg-[#112240]">
                {emblemImgOk ? (
                  <img
                    src="/src/assets/images/creator_emblem_1797426972135.jpg"
                    alt={t.creator.name}
                    referrerPolicy="no-referrer"
                    onError={() => setEmblemImgOk(false)}
                    className="w-full h-full object-cover"
                  />
                ) : (
                  <div className="w-full h-full flex items-center justify-center text-[#F9D5E5] font-bold text-xl">
                    R
                  </div>
                )}
              </div>
              <div>
                <p className="text-xs font-medium text-[#F9D5E5] mb-1">{t.creator.kicker}</p>
                <h2 className="text-xl sm:text-2xl font-bold text-white">
                  <span dir="ltr">{t.creator.name}</span>
                </h2>
                <p className="text-sm text-[#7DD3FC] font-medium mt-0.5">{t.creator.role}</p>
                <p className="text-sm text-slate-300 mt-3 max-w-2xl leading-relaxed">{t.creator.bio}</p>
              </div>
            </div>

            <div className="flex flex-col sm:flex-row md:flex-col gap-3 shrink-0 w-full md:w-auto">
              <button
                type="button"
                onClick={() => onNavigate('calculator')}
                className="inline-flex items-center justify-center gap-2 bg-[#7DD3FC] hover:bg-[#BAE6FD] text-[#0A192F] font-semibold text-sm px-5 py-2.5 rounded-lg transition-colors whitespace-nowrap shrink-0 cursor-pointer"
              >
                <span>{t.hero.ctaPrimary}</span>
                <ArrowIcon className="w-4 h-4" />
              </button>
            </div>
          </div>
        </div>
      </section>
    </div>
  );
};

import React, { useState } from 'react';
import type { Lang, ResultLine } from '../types';

const PALETTE = [
  '#0A192F', // Primary Navy
  '#0284C7', // Sky Blue
  '#38BDF8', // Baby Blue Strong
  '#1E3A8A', // Indigo Navy
  '#7DD3FC', // Baby Blue Soft
  '#0369A1', // Ocean Blue
  '#64748B', // Slate
  '#E11D48', // Subtle Rose Accent (high contrast)
];

interface ChartsProps {
  lines: ResultLine[];
  totalKwh: number;
  lang: Lang;
  barTitle: string;
  pieTitle: string;
}

export const Charts: React.FC<ChartsProps> = ({ lines, totalKwh, lang, barTitle, pieTitle }) => {
  const [hoveredId, setHoveredId] = useState<string | null>(null);
  const sorted = [...lines].sort((a, b) => b.monthlyKwh - a.monthlyKwh);
  const maxKwh = Math.max(...sorted.map((l) => l.monthlyKwh), 1);

  // Compute SVG donut slices
  const radius = 84;
  const circumference = 2 * Math.PI * radius;
  let cumulativeFraction = 0;

  const slices = sorted.map((line, idx) => {
    const fraction = totalKwh > 0 ? line.monthlyKwh / totalKwh : 0;
    const dashLength = fraction * circumference;
    const dashOffset = -cumulativeFraction * circumference;
    cumulativeFraction += fraction;
    return {
      line,
      color: PALETTE[idx % PALETTE.length],
      dashLength,
      dashOffset,
    };
  });

  const activeSlice = slices.find((s) => s.line.id === hoveredId) || slices[0] || null;
  const kwhLabel = lang === 'ar' ? 'ك.و.س' : 'kWh';

  return (
    <div className="grid grid-cols-1 lg:grid-cols-2 gap-6">
      {/* 1. Bar Chart */}
      <div className="bg-white border border-slate-200 rounded-xl p-6">
        <h3 className="text-base font-semibold text-[#0A192F] mb-5">{barTitle}</h3>
        <div className="space-y-4">
          {sorted.map((line, idx) => {
            const widthPct = Math.max(2, (line.monthlyKwh / maxKwh) * 100);
            const color = PALETTE[idx % PALETTE.length];
            const isHovered = hoveredId === line.id;
            return (
              <div
                key={line.id}
                onMouseEnter={() => setHoveredId(line.id)}
                onMouseLeave={() => setHoveredId(null)}
                className="group cursor-default"
              >
                <div className="flex items-baseline justify-between gap-3 text-sm mb-1.5">
                  <span className="font-medium text-[#0A192F] truncate">{line.name}</span>
                  <span className="font-num text-xs font-medium text-slate-700 whitespace-nowrap shrink-0">
                    {line.monthlyKwh.toFixed(2)} {kwhLabel}
                  </span>
                </div>
                <div className="w-full h-3 bg-slate-100 rounded-md overflow-hidden">
                  <div
                    className="h-full rounded-md transition-all duration-200"
                    style={{
                      width: `${widthPct}%`,
                      backgroundColor: color,
                      opacity: hoveredId && !isHovered ? 0.55 : 1,
                    }}
                  />
                </div>
              </div>
            );
          })}
        </div>
      </div>

      {/* 2. Pie / Donut Chart */}
      <div className="bg-white border border-slate-200 rounded-xl p-6">
        <h3 className="text-base font-semibold text-[#0A192F] mb-5">{pieTitle}</h3>
        <div className="flex flex-col sm:flex-row items-center gap-6">
          <div className="relative w-52 h-52 shrink-0">
            <svg viewBox="0 0 220 220" className="w-full h-full -rotate-90" role="img" aria-label={pieTitle}>
              <circle cx="110" cy="110" r={radius} fill="none" stroke="#F1F5F9" strokeWidth="28" />
              {slices.map((s) => {
                const isHovered = hoveredId === s.line.id;
                return (
                  <circle
                    key={s.line.id}
                    cx="110"
                    cy="110"
                    r={radius}
                    fill="none"
                    stroke={s.color}
                    strokeWidth={isHovered ? 34 : 28}
                    strokeDasharray={`${s.dashLength} ${circumference}`}
                    strokeDashoffset={s.dashOffset}
                    className="transition-all duration-200 cursor-pointer"
                    onMouseEnter={() => setHoveredId(s.line.id)}
                    onMouseLeave={() => setHoveredId(null)}
                  />
                );
              })}
            </svg>
            {activeSlice && (
              <div className="absolute inset-0 flex flex-col items-center justify-center text-center px-6 pointer-events-none">
                <span className="font-num text-xl font-bold text-[#0A192F]">
                  {activeSlice.line.sharePercent.toFixed(1)}%
                </span>
                <span className="text-xs font-medium text-slate-600 line-clamp-2 mt-0.5">
                  {activeSlice.line.name}
                </span>
              </div>
            )}
          </div>

          <div className="flex-1 w-full space-y-2.5">
            {slices.map((s) => (
              <div
                key={s.line.id}
                onMouseEnter={() => setHoveredId(s.line.id)}
                onMouseLeave={() => setHoveredId(null)}
                className="flex items-center justify-between gap-3 text-sm py-1 px-2 rounded-md hover:bg-slate-50 transition-colors cursor-default"
              >
                <div className="flex items-center gap-2.5 min-w-0">
                  <span
                    className="w-3 h-3 rounded-sm shrink-0"
                    style={{ backgroundColor: s.color }}
                  />
                  <span className="text-slate-800 truncate">{s.line.name}</span>
                </div>
                <span className="font-num text-xs font-semibold text-[#0A192F] shrink-0">
                  {s.line.sharePercent.toFixed(1)}%
                </span>
              </div>
            ))}
          </div>
        </div>
      </div>
    </div>
  );
};

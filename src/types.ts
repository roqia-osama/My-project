export type Lang = 'en' | 'ar';
export type PageTab = 'home' | 'calculator' | 'results';

export interface CatalogAppliance {
  id: number;
  slug: string;
  nameEn: string;
  nameAr: string;
  defaultWatts: number;
}

export interface TariffBlock {
  upTo: number | null;
  rate: number;
}

export interface TariffBand {
  order: number;
  maxKwh: number | null;
  fee: number;
  blocks: TariffBlock[];
}

export interface TariffInfo {
  countryCode: string;
  countryNameEn: string;
  countryNameAr: string;
  currencyCode: string;
  hasVerifiedTariff: boolean;
  tariffId: string;
  vatRate: number;
  effectiveDate: string;
  updatedDate: string;
  source: string;
  noteEn: string;
  noteAr: string;
  bands: TariffBand[];
}

export interface ApplianceInput {
  id: string;
  name: string;
  watts: number;
  quantity: number;
  hoursPerDay: number;
  daysPerMonth: number;
  isCustom: boolean;
}

export interface ValidationError {
  field: string;
  index: number;
  code: string;
  messageEn: string;
  messageAr: string;
}

export interface CalculationBlock {
  labelEn: string;
  labelAr: string;
  kwh: number;
  ratePerKwh: number;
  cost: number;
}

export interface ResultLine {
  id: string;
  name: string;
  watts: number;
  quantity: number;
  hoursPerDay: number;
  daysPerMonth: number;
  isCustom: boolean;
  monthlyKwh: number;
  sharePercent: number;
  estimatedCost: number;
}

export interface SavingTip {
  category: string;
  titleEn: string;
  titleAr: string;
  bodyEn: string;
  bodyAr: string;
  savingAmount?: number;
}

export interface CalculationResults {
  ok: boolean;
  error?: string;
  index?: number;
  errors?: ValidationError[];
  month: number;
  year: number;
  maxDaysInMonth: number;
  countryCode: string;
  countryNameEn: string;
  countryNameAr: string;
  currencyCode: string;
  isCustomRate: boolean;
  hasVerifiedTariff: boolean;
  tariffId: string;
  effectiveDate: string;
  updatedDate: string;
  source: string;
  noteEn: string;
  noteAr: string;
  activeBandLabelEn: string;
  activeBandLabelAr: string;
  totalKwh: number;
  energySubtotal: number;
  fixedServiceFee: number;
  vatAmount: number;
  vatRate: number;
  totalBill: number;
  hasHighestConsumer: boolean;
  highestApplianceName: string;
  highestApplianceKwh: number;
  highestApplianceShare: number;
  blocks: CalculationBlock[];
  lines: ResultLine[];
  tips: SavingTip[];
}

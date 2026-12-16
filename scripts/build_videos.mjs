import { GoogleGenAI } from '@google/genai';
import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';

const ROOT = process.cwd();
const TMP = path.join(ROOT, '.tmp_video_build');
fs.mkdirSync(TMP, { recursive: true });
fs.mkdirSync(path.join(ROOT, 'public', 'assets'), { recursive: true });
fs.mkdirSync(path.join(ROOT, 'private'), { recursive: true });

const HERO_IMG = path.join(ROOT, 'src', 'assets', 'images', 'hero_smart_energy_1797426972808.jpg');
const APPLIANCES_IMG = path.join(ROOT, 'src', 'assets', 'images', 'intro_appliances_scene_1797426973656.jpg');
const EMBLEM_IMG = path.join(ROOT, 'src', 'assets', 'images', 'creator_emblem_1797426972135.jpg');

const apiKey = process.env.GEMINI_API_KEY || '';
const ai = apiKey ? new GoogleGenAI({ apiKey }) : null;

function writeWavFromPcm24k(pcmBuffer, outPath) {
  const numChannels = 1;
  const sampleRate = 24000;
  const bitsPerSample = 16;
  const byteRate = (sampleRate * numChannels * bitsPerSample) / 8;
  const blockAlign = (numChannels * bitsPerSample) / 8;
  const dataSize = pcmBuffer.length;
  const header = Buffer.alloc(44);
  header.write('RIFF', 0);
  header.writeUInt32LE(36 + dataSize, 4);
  header.write('WAVE', 8);
  header.write('fmt ', 12);
  header.writeUInt32LE(16, 16);
  header.writeUInt16LE(1, 20);
  header.writeUInt16LE(numChannels, 22);
  header.writeUInt32LE(sampleRate, 24);
  header.writeUInt32LE(byteRate, 28);
  header.writeUInt16LE(blockAlign, 32);
  header.writeUInt16LE(bitsPerSample, 34);
  header.write('data', 36);
  header.writeUInt32LE(dataSize, 40);
  fs.writeFileSync(outPath, Buffer.concat([header, pcmBuffer]));
}

async function generateVoiceover(text, outWav, fallbackDurationSec = 7) {
  if (ai) {
    for (let attempt = 1; attempt <= 3; attempt++) {
      try {
        const res = await ai.models.generateContent({
          model: 'gemini-2.5-flash-preview-tts',
          contents: [{ parts: [{ text }] }],
          config: {
            responseModalities: ['AUDIO'],
            speechConfig: { voiceConfig: { prebuiltVoiceConfig: { voiceName: 'Aoede' } } },
          },
        });
        const inlineData = res.candidates?.[0]?.content?.parts?.[0]?.inlineData;
        if (inlineData?.data) {
          const pcm = Buffer.from(inlineData.data, 'base64');
          const rawWav = outWav.replace('.wav', '.raw.wav');
          writeWavFromPcm24k(pcm, rawWav);
          // Pad 0.45s silence before & 0.65s after, normalize volume, resample to 44.1kHz stereo
          execFileSync('ffmpeg', [
            '-y', '-i', rawWav,
            '-af', 'adelay=350|350,apad=pad_dur=0.65,loudnorm=I=-16:TP=-1.5:LRA=11',
            '-ar', '44100', '-ac', '2',
            outWav,
          ], { stdio: 'ignore' });
          fs.unlinkSync(rawWav);
          const durStr = execFileSync('ffprobe', [
            '-v', 'error', '-show_entries', 'format=duration',
            '-of', 'default=noprint_wrappers=1:nokey=1', outWav,
          ], { encoding: 'utf8' }).trim();
          return Math.max(3.5, parseFloat(durStr) || fallbackDurationSec);
        }
      } catch (err) {
        console.warn(`[tts] Attempt ${attempt} failed for ${path.basename(outWav)}:`, err?.message || err);
        await new Promise((r) => setTimeout(r, 1000 * attempt));
      }
    }
  }
  // Fallback soft harmonic tone if TTS unavailable
  execFileSync('ffmpeg', [
    '-y', '-f', 'lavfi',
    '-i', `sine=frequency=220:sample_rate=44100:duration=${fallbackDurationSec}`,
    '-af', 'volume=0.04,afade=t=in:st=0:d=0.4,afade=t=out:st=' + (fallbackDurationSec - 0.5) + ':d=0.5',
    '-ac', '2',
    outWav,
  ], { stdio: 'ignore' });
  return fallbackDurationSec;
}

// ASS colors are &HAABBGGRR (BGR order!)
// Navy: #0A192F -> &H002F190A
// CardNavy: #112240 -> &H00402211
// BabyBlue: #7DD3FC -> &H00FCD37D
// SoftBabyBlue: #BAE6FD -> &H00FDE6BA
// White: #FFFFFF -> &H00FFFFFF
// BabyPink: #F9D5E5 -> &H00E5D5F9
function buildAssFile(assPath, durationSec, events) {
  const endTs = formatAssTime(durationSec);
  const header = `[Script Info]
ScriptType: v4.00+
PlayResX: 1280
PlayResY: 720
WrapStyle: 0

[V4+ Styles]
Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding
Style: EnKicker,Noto Sans,22,&H00FCD37D,&H000000FF,&H002F190A,&H00000000,-1,0,0,0,100,100,0.8,0,1,0,0,7,70,70,40,1
Style: EnTitle,Noto Sans,40,&H00FFFFFF,&H000000FF,&H002F190A,&H00000000,-1,0,0,0,100,100,0,0,1,1,0,7,70,70,40,1
Style: EnBody,Noto Sans,24,&H00FDE6BA,&H000000FF,&H002F190A,&H00000000,0,0,0,0,100,100,0,0,1,0,0,7,70,70,40,1
Style: PinkTag,Noto Sans,22,&H00E5D5F9,&H000000FF,&H002F190A,&H00000000,-1,0,0,0,100,100,0.5,0,1,0,0,5,70,70,40,1
Style: CodeMono,JetBrains Mono,20,&H00FDE6BA,&H000000FF,&H002F190A,&H00000000,0,0,0,0,100,100,0,0,1,0,0,7,70,70,40,1
Style: ArTitle,Noto Kufi Arabic,34,&H00FFFFFF,&H000000FF,&H002F190A,&H00000000,-1,0,0,0,100,100,0,0,1,1,0,8,70,70,40,1
Style: ArSub,Noto Sans Arabic,27,&H00FFFFFF,&H000000FF,&H002F190A,&H902F190A,-1,0,0,0,100,100,0,0,1,2,0,2,80,80,38,1

[Events]
Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text
`;
  const lines = events.map((ev) => {
    const start = ev.start !== undefined ? formatAssTime(ev.start) : '0:00:00.00';
    const end = ev.end !== undefined ? formatAssTime(ev.end) : endTs;
    return `Dialogue: ${ev.layer ?? 0},${start},${end},${ev.style},,0,0,0,,${ev.text}`;
  });
  fs.writeFileSync(assPath, header + lines.join('\n') + '\n', 'utf8');
}

function formatAssTime(sec) {
  const h = Math.floor(sec / 3600);
  const m = Math.floor((sec % 3600) / 60);
  const s = (sec % 60).toFixed(2).padStart(5, '0');
  return `${h}:${String(m).padStart(2, '0')}:${s}`;
}

function renderSceneSegment({ idx, prefix, bgImage, dimOpacity, durationSec, assPath, wavPath }) {
  const outMp4 = path.join(TMP, `${prefix}_scene_${idx}.mp4`);
  const frames = Math.ceil(durationSec * 25);
  const fadeOutStart = Math.max(0.1, durationSec - 0.45);

  const args = ['-y'];
  if (bgImage) {
    args.push('-loop', '1', '-t', String(durationSec), '-i', bgImage);
  } else {
    args.push('-f', 'lavfi', '-i', `color=c=0x0A192F:s=1280x720:r=25:d=${durationSec}`);
  }
  args.push('-i', wavPath);

  const vfParts = [];
  if (bgImage) {
    // Subtle smooth scale & crop to 1280x720 + dark Navy scrim for high legibility
    vfParts.push(
      `scale=1360:765:force_original_aspect_ratio=increase,crop=1280:720,drawbox=x=0:y=0:w=1280:h=720:color=0x0A192F@${dimOpacity}:t=fill`
    );
  }
  // Top accent bar (Baby Blue) + bottom subtitle scrim
  vfParts.push(`drawbox=x=0:y=0:w=1280:h=6:color=0x7DD3FC@1:t=fill`);
  vfParts.push(`drawbox=x=48:y=568:w=1184:h=120:color=0x0A192F@0.86:t=fill`);
  vfParts.push(`drawbox=x=48:y=568:w=1184:h=2:color=0x7DD3FC@0.45:t=fill`);
  vfParts.push(`ass=${assPath}`);
  vfParts.push(`fade=t=in:st=0:d=0.4,fade=t=out:st=${fadeOutStart.toFixed(2)}:d=0.45`);

  args.push(
    '-vf', vfParts.join(','),
    '-t', String(durationSec),
    '-r', '25',
    '-c:v', 'libx264',
    '-preset', 'medium',
    '-profile:v', 'main',
    '-level', '3.1',
    '-pix_fmt', 'yuv420p',
    '-c:a', 'aac',
    '-b:a', '128k',
    '-ar', '44100',
    '-ac', '2',
    '-shortest',
    outMp4
  );

  execFileSync('ffmpeg', args, { stdio: 'ignore' });
  return outMp4;
}

function concatSegments(segmentPaths, finalMp4Path) {
  const listFile = path.join(TMP, path.basename(finalMp4Path) + '_concat.txt');
  fs.writeFileSync(listFile, segmentPaths.map((p) => `file '${p}'`).join('\n') + '\n');
  execFileSync('ffmpeg', [
    '-y',
    '-f', 'concat',
    '-safe', '0',
    '-i', listFile,
    '-c:v', 'libx264',
    '-profile:v', 'main',
    '-level', '3.1',
    '-pix_fmt', 'yuv420p',
    '-c:a', 'aac',
    '-b:a', '128k',
    '-movflags', '+faststart',
    finalMp4Path,
  ], { stdio: 'ignore' });
}

async function buildIntroVideo() {
  console.log('[video 1] Building public/assets/intro.mp4 ...');
  const scenes = [
    {
      bg: APPLIANCES_IMG,
      dim: 0.58,
      voice: 'عمرك فكرت قبل كده إنت بتستهلك كهرباء قد إيه في بيتك؟ أو إيه أكتر جهاز عندك بيسحب كهرباء وبيأثر على الفاتورة؟',
      subtitle: 'عمرك فكرت إنت بتستهلك كهرباء قد إيه؟ وإيه أكتر جهاز بيسحب كهرباء؟',
      kicker: 'SCENE 01  ·  ENERGY AWARENESS',
      title: 'What Drives Your Monthly Electricity Bill?',
      body: 'Every household appliance contributes differently to your monthly kWh total.',
      arHeading: 'فهم استهلاك الكهرباء المنزلي',
    },
    {
      bg: APPLIANCES_IMG,
      dim: 0.72,
      voice: 'كل جهاز بنستخدمه يوميًا ليه استهلاك مختلف، وعلشان نعرف نتحكم في استهلاكنا، لازم الأول نفهمه.',
      subtitle: 'كل جهاز ليه استهلاك مختلف — وعلشان نتحكم في استهلاكنا لازم نفهمه.',
      kicker: 'SCENE 02  ·  APPLIANCE POWER PROFILE',
      title: 'Different Wattages, Different Daily Impacts',
      body: 'Air Conditioner (1500 W)  ·  Water Heater (1500 W)  ·  Refrigerator (150 W)  ·  LED Lighting (15 W)',
      arHeading: 'مقارنة قدرة الأجهزة المنزلية اليومية',
    },
    {
      bg: HERO_IMG,
      dim: 0.62,
      voice: 'ومن هنا جات فكرة Electricity Consumption Calculator. موقع بيساعدك تحسب استهلاك أجهزتك الكهربائية، وتعرف التكلفة الشهرية المتوقعة لاستهلاكك.',
      subtitle: 'موقع Electricity Consumption Calculator لحساب الاستهلاك والتكلفة المتوقعة',
      kicker: 'SCENE 03  ·  THE SOLUTION',
      title: 'Electricity Consumption Calculator',
      body: 'Smart Energy. Better Living.  —  Powered by a verified C++ calculation engine.',
      arHeading: 'حاسبة استهلاك الكهرباء الذكية',
    },
    {
      bg: null,
      dim: 0.0,
      voice: 'كل اللي عليك إنك تختار الدولة، وتحدد الأجهزة اللي عندك، وتدخل قدرة كل جهاز ومدة استخدامه. ولو جهازك مش موجود في القائمة، تقدر تضيفه بنفسك بكل سهولة.',
      subtitle: 'اختَر الدولة · حدد أجهزتك · أدخل القدرة ومدة الاستخدام أو أضف جهازاً مخصصاً',
      kicker: 'SCENE 04  ·  SIMPLE WORKFLOW',
      title: '3 Clear Steps to Calculate',
      body: '1. Select Country (Egypt, Saudi Arabia, Libya) or Custom Tariff\\N2. Pick from 15 Predefined Appliances or Add Your Own\\N3. Enter Watts, Quantity, Hours/Day & Days/Month',
      arHeading: 'خطوات بسيطة لحساب استهلاكك بدقة',
    },
    {
      bg: HERO_IMG,
      dim: 0.74,
      voice: 'وفي ثواني هتقدر تشوف استهلاكك الشهري، والتكلفة التقديرية، وكمان تعرف أنهي جهاز بيستهلك كهرباء أكتر من غيره.',
      subtitle: 'اعرف استهلاكك الشهري والتكلفة التقديرية والجهاز الأعلى استهلاكاً في ثوانٍ',
      kicker: 'SCENE 05  ·  RESULTS & INSIGHTS',
      title: 'Instant Dashboard, Charts & Smart Tips',
      body: 'Total kWh  ·  Tariff Slab Breakdown  ·  Bar & Pie Charts  ·  Top Energy Consumer Alert',
      arHeading: 'لوحة النتائج والرسوم البيانية والتوصيات',
    },
    {
      bg: EMBLEM_IMG,
      dim: 0.76,
      voice: 'ببساطة، الفكرة مش بس إننا نحسب استهلاك الكهرباء، لكن إننا نفهمه ونعرف نتعامل معاه بشكل أذكى. المشروع من تصميم وتنفيذ رقية أسامة حسان درويش، مهندسة أنظمة ذكية.',
      subtitle: 'المشروع من تصميم وتنفيذ: رقية أسامة حسان درويش — مهندسة أنظمة ذكية',
      kicker: 'ELECTRICITY CONSUMPTION CALCULATOR',
      title: 'Roqia Osama Hassan Darwish',
      body: 'Intelligent Systems Engineer\\NSmart Energy. Better Living.',
      arHeading: 'طاقة ذكية لحياة أفضل',
      isOutro: true,
    },
  ];

  const segPaths = [];
  for (let i = 0; i < scenes.length; i++) {
    const s = scenes[i];
    const wavPath = path.join(TMP, `intro_${i}.wav`);
    const assPath = path.join(TMP, `intro_${i}.ass`);
    const dur = await generateVoiceover(s.voice, wavPath, 7);

    const events = [
      { style: 'EnKicker', text: `{\\an7\\pos(70,64)\\fad(250,250)}${s.kicker}` },
      { style: 'EnTitle', text: `{\\an7\\pos(70,112)\\fad(250,250)}${s.title}` },
      { style: 'ArTitle', text: `{\\an9\\pos(1210,190)\\fad(250,250)}${s.arHeading}` },
      { style: 'EnBody', text: `{\\an7\\pos(70,285)\\fad(250,250)}${s.body}` },
      { style: 'ArSub', text: `{\\an5\\pos(640,628)}${s.subtitle}` },
    ];
    if (s.isOutro) {
      events.push({
        style: 'PinkTag',
        text: `{\\an7\\pos(70,248)\\fad(300,300)}Creator & Lead Engineer  ·  Level 1 Engineering Project`,
      });
    }
    buildAssFile(assPath, dur, events);
    segPaths.push(renderSceneSegment({
      idx: i, prefix: 'intro', bgImage: s.bg, dimOpacity: s.dim, durationSec: dur, assPath, wavPath,
    }));
  }

  concatSegments(segPaths, path.join(ROOT, 'public', 'assets', 'intro.mp4'));
  console.log('[video 1] Created public/assets/intro.mp4');
}

async function buildTechnicalVideo() {
  console.log('[video 2] Building private/technical.mp4 ...');
  const scenes = [
    {
      bg: HERO_IMG,
      dim: 0.80,
      voice: 'عمرك فكرت استهلاك الكهرباء اللي بنشوفه في آخر الشهر بيتحسب إزاي في الخلفية؟ النهارده مش هنحكي كلام نظري عن فكرة المشروع، إحنا هننزل جوه كود الـ C++ نفسه، ونشوف سطر بسطر إزاي الفكرة بقت calculation engine وbackend server وحتى protected video access ليا أنا بس على الويبسايت. يلا بينا ندخل جوه الكود!',
      subtitle: 'نظرة عميقة داخل كود السي بلس بلس: محرك الحسابات والخادم والوصول المحمي',
      kicker: 'SCENE 01  ·  CREATOR TECHNICAL WALKTHROUGH',
      title: 'Inside the C++ Backend Engine',
      code: `// Electricity Consumption Calculator — C++17 Core\nsrc/core.hpp           -> Appliance, Band, Tariff, Block, Line, Results\nsrc/core.cpp           -> validateRequest(), monthlyKwh(), billFor()\nsrc/authentication.cpp -> PBKDF2-HMAC-SHA256 + CSPRNG Sessions + Rate Limit\nsrc/main.cpp           -> HTTP/1.1 Server + Protected MP4 Range Streaming`,
    },
    {
      bg: null,
      dim: 0.0,
      voice: 'البنية البرمجية بتفصل محرك الحسابات في core.hpp و core.cpp عن خادم الويب في main.cpp وقاعدة بيانات SQLite في db/seed.sql. الـ structs الأساسية زي Appliance و Band و Tariff و Block و Line و Results بتسمح بتحميل الأسعار من القاعدة بدون تغيير منطق الحساب.',
      subtitle: 'فصل محرك الحسابات عن خادم الويب وتخزين التعريفات في قاعدة بيانات محلية',
      kicker: 'SCENE 02  ·  ARCHITECTURE & DATA STRUCTURES',
      title: 'Clean Separation: Core Engine, HTTP & SQLite',
      code: `struct Appliance { string id, name; double watts; int quantity; double hoursPerDay; int daysPerMonth; };\nstruct Band      { int order; double minKwh, maxKwh, ratePerKwh, fixedFee; string bracketRule; };\nstruct Tariff    { string countryCode, currencyCode, model; double vatRate; vector<Band> bands; };\nstruct Block     { string labelEn, labelAr; double kwh, ratePerKwh, cost; };\nstruct Results   { bool ok; double totalKwh, energySubtotal, fixedServiceFee, vatAmount, totalBill; };`,
    },
    {
      bg: null,
      dim: 0.0,
      voice: 'كل المدخلات بتتراجع في الـ C++ backend قبل أي حساب: التحقق من عدد أيام الشهر حتى في السنة الكبيسة، التأكد من عدم فراغ اسم الجهاز، إن القدرة أكبر من الصفر، العدد رقم صحيح موجب، الساعات بين صفر و24، ورفض القوائم الفارغة. وبيتم التحقق من كل الحالات دي في tests/test.cpp.',
      subtitle: 'التحقق الصارم من المدخلات في الخادم واختبارات الوحدة الآلية',
      kicker: 'SCENE 03  ·  BACKEND VALIDATION & UNIT TESTS',
      title: 'Strict C++ Validation & 32 Automated Unit Tests',
      code: `int maxDays = daysInMonth(req.month, req.year); // Handles leap-year Feb (28 vs 29)\nif (trimmedName.empty())              errors.push_back("EMPTY_NAME");\nif (a.watts <= 0.0)                   errors.push_back("INVALID_WATTS");\nif (a.quantity < 1)                   errors.push_back("INVALID_QUANTITY");\nif (a.hoursPerDay <= 0 || > 24.0)     errors.push_back("INVALID_HOURS");\nif (a.daysPerMonth < 1 || > maxDays)  errors.push_back("INVALID_DAYS");`,
    },
    {
      bg: null,
      dim: 0.0,
      voice: 'معادلة الاستهلاك الشهري بتحسب الكيلووات ساعة بضرب القدرة بالوات في العدد في ساعات اليوم في أيام الشهر مقسوماً على ألف. بعدها دالة billFor بتطبق شرائح مصر السبع سواء الشرائح المتدرجة أو المحاسبة الكلية مع رسوم الخدمة، أو شرائح السعودية مع ضريبة 15 في المية، أو تعريفة ليبيا، أو السعر المخصص.',
      subtitle: 'حساب الكيلووات ساعة وتطبيق الشرائح المتدرجة والضرائب والرسوم المخصصة',
      kicker: 'SCENE 04  ·  CONSUMPTION & TARIFF CALCULATION',
      title: 'monthlyKwh() & Tariff Logic in billFor()',
      code: `double monthlyKwh(const Appliance& a) {\n    return (a.watts * a.quantity * a.hoursPerDay * a.daysPerMonth) / 1000.0;\n}\n// EgyptERA (TIERED_SLAB_WHOLE_OR_MARGINAL): WHOLE_FLAT at 101-200, 651-1000, >1000 + fee\n// Saudi SEC (PROGRESSIVE_BLOCKS): 0-6000 @ 0.18 SAR, >6000 @ 0.30 SAR + 15% VAT\n// Libya GECOL (FLAT_RATE): 0.020 LYD/kWh | Custom Mode: user rate + VAT + fixed fee`,
    },
    {
      bg: null,
      dim: 0.0,
      voice: 'في مرحلة تجميع النتائج، المحرك بيحسب إجمالي الاستهلاك والفاتورة الكلية أولاً، وبعدها بيحدد نسبة مساهمة كل جهاز والجهاز الأعلى استهلاكاً، وبيوضح إن توزيع التكلفة على الأجهزة هو تقدير نسبي في حالة الشرائح التصاعدية، وبيولد نصائح ذكية مخصصة حسب بيانات المستخدم.',
      subtitle: 'تجميع النتائج وتحديد الجهاز الأعلى استهلاكاً وتوليد نصائح التوفير الذكية',
      kicker: 'SCENE 05  ·  AGGREGATION & SMART TIPS',
      title: 'Results Aggregation & Personalized Saving Tips',
      code: `billFor(rawTotalKwh, activeTariff, res); // True total bill from total kWh\nline.sharePercent  = roundTo((line.monthlyKwh / rawTotalKwh) * 100.0, 1);\nline.estimatedCost = roundTo((line.monthlyKwh / rawTotalKwh) * res.totalBill, decimals);\n// Proportional appliance cost is explicitly labeled as an estimate under progressive slabs\nres.tips = generateSmartTips(res); // Top consumer, >=1200W loads, >=8h/day & slab alerts`,
    },
    {
      bg: null,
      dim: 0.0,
      voice: 'لحماية الفيديو التقني الخاص بالمنشئ، الكود السري محفوظ خارج المجلد العام سواء في متغيرات البيئة أو كـ PBKDF2-HMAC-SHA256 hash داخل قاعدة البيانات. تسجيل الدخول بيتم بمقارنة ثابتة الزمن مع rate limiting بعد 5 محاولات فاشلة، وجلسات عشوائية 256 بت من /dev/urandom داخل HttpOnly cookies تنتهي صلاحيتها تلقائياً، والفيديو محفوظ في مجلد private المحمي للعرض والتحميل.',
      subtitle: 'حماية حقيقية في الخادم: تشفير الكود، جلسات عشوائية، تحديد المحاولات، ومجلد معزول',
      kicker: 'SCENE 06  ·  CREATOR AUTHENTICATION & SECURITY',
      title: 'Server-Side Security & Protected MP4 Delivery',
      code: `// Zero secrets in HTML/JS or public/ — verified strictly in C++ backend\nstd::string token = randomHexBytes(32); // 256-bit CSPRNG from /dev/urandom\n// PBKDF2-HMAC-SHA256 (100,000 iters) + constantTimeEqual() + 429 rate limiting\n// Cookie: HttpOnly; SameSite=None; Secure (HTTPS) | 2h TTL per-visitor session map\n// GET /api/private/video & /api/private/video/download -> auth.isAuthenticated(sid)`,
    },
    {
      bg: EMBLEM_IMG,
      dim: 0.78,
      voice: 'ده كان ملخص سريع ومباشر للي بيحصل جوه كود الـ C++ في Electricity Consumption Calculator. This is just a Level 1 start—imagine what is coming next. Thank you for watching.',
      subtitle: 'ده كان ملخص سريع ومباشر للي بيحصل جوه كود المشروع — بداية المستوى الأول فقط!',
      kicker: 'SCENE 07  ·  OUTRO',
      title: 'Roqia Osama Hassan Darwish',
      code: `Intelligent Systems Engineer\nProject: Electricity Consumption Calculator\nTagline: Smart Energy. Better Living.\n\nThis is just a Level 1 start — imagine what's coming next.\nThank you for watching.`,
      isOutro: true,
    },
  ];

  const segPaths = [];
  for (let i = 0; i < scenes.length; i++) {
    const s = scenes[i];
    const wavPath = path.join(TMP, `tech_${i}.wav`);
    const assPath = path.join(TMP, `tech_${i}.ass`);
    const codePath = path.join(TMP, `tech_code_${i}.txt`);
    fs.writeFileSync(codePath, s.code, 'utf8');
    const dur = await generateVoiceover(s.voice, wavPath, 8);

    const events = [
      { style: 'EnKicker', text: `{\\an7\\pos(70,56)\\fad(250,250)}${s.kicker}` },
      { style: 'EnTitle', text: `{\\an7\\pos(70,98)\\fad(250,250)}${s.title}` },
      { style: 'ArSub', text: `{\\an5\\pos(640,628)}${s.subtitle}` },
    ];
    if (s.isOutro) {
      events.push({
        style: 'PinkTag',
        text: `{\\an7\\pos(70,152)\\fad(300,300)}Creator-Only Technical Documentation  ·  Verified C++17 Implementation`,
      });
    }
    buildAssFile(assPath, dur, events);
    segPaths.push(renderSceneSegment({
      idx: i, prefix: 'tech', bgImage: s.bg, dimOpacity: s.dim, durationSec: dur, assPath, codeTextPath: codePath, wavPath,
    }));
  }

  concatSegments(segPaths, path.join(ROOT, 'private', 'technical.mp4'));
  console.log('[video 2] Created private/technical.mp4');
}

async function main() {
  await buildIntroVideo();
  await buildTechnicalVideo();
  fs.rmSync(TMP, { recursive: true, force: true });
  console.log('[done] Both MP4 videos generated successfully.');
}

main().catch((err) => {
  console.error('[error] Video build failed:', err);
  process.exit(1);
});

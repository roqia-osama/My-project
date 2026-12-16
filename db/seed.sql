-- Electricity Consumption Calculator — Original Seed Data
-- Preserves the exact countries, tariffs, blocks, and 15 appliances from the original C++ project.

DELETE FROM blocks;
DELETE FROM tariffs;
DELETE FROM countries;
DELETE FROM appliances;

INSERT INTO countries VALUES
('EG','Egypt','مصر','EGP'),
('SA','Saudi Arabia','السعودية','SAR'),
('LY','Libya','ليبيا','LYD');

INSERT INTO tariffs VALUES
('EG2608','EG','2026-08-01','2026-12-16','https://egytric.com/en/blog/home-charging-electricity-bill-egypt (cites EgyptERA)',0,
 'Secondary source. Includes service fee; excludes stamp duty and other items.','مصدر ثانوي. يشمل رسوم خدمة العملاء ولا يشمل الدمغة والبنود الأخرى.'),
('SA2018','SA','2018-01-01','2026-12-16','https://www.se.com.sa/en/Ourservices/ColumnC/Bills-and-Consumption/ConsumptionTariffs',0.15,
 'Includes 15% VAT; excludes meter fee.','يشمل ضريبة القيمة المضافة 15٪ ولا يشمل رسوم العداد.'),
('SA2027','SA','2027-01-01','2026-12-16','https://saudigazette.com.sa/article/665754',0.15,
 'Includes 15% VAT; excludes meter fee.','يشمل ضريبة القيمة المضافة 15٪ ولا يشمل رسوم العداد.');

INSERT INTO blocks VALUES
('EG2608',50,1,50,0.68),
('EG2608',100,2,50,0.68),('EG2608',100,2,100,0.98),
('EG2608',200,6,200,1.15),
('EG2608',350,11,200,1.15),('EG2608',350,11,350,1.73),
('EG2608',650,15,200,1.15),('EG2608',650,15,350,1.73),('EG2608',650,15,650,2.14),
('EG2608',1000,25,1000,2.41),
('EG2608',1e12,40,1e12,2.74),
('SA2018',1e12,0,6000,0.18),('SA2018',1e12,0,1e12,0.30),
('SA2027',1e12,0,6000,0.21),('SA2027',1e12,0,1e12,0.33);

INSERT INTO appliances VALUES
('Air Conditioner','مكيف',1500),
('Refrigerator','ثلاجة',150),
('Television','تلفزيون',100),
('Washing Machine','غسالة',500),
('Microwave','ميكروويف',1200),
('Electric Oven','فرن كهربائي',2000),
('Electric Heater','دفاية',1500),
('Fan','مروحة',70),
('Water Heater','سخان مياه',2000),
('Laptop','حاسوب محمول',65),
('Desktop Computer','حاسوب مكتبي',250),
('Lighting','إضاءة',10),
('Electric Iron','مكواة',1200),
('Dishwasher','غسالة أطباق',1500),
('Water Pump','مضخة مياه',750);

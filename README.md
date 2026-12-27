# Dr. Barlo GE-7 Pro v1.1 (Windows 64-bit VST3)

Boss GE-7 aktif paralel **gyrator** topolojisi, **666 Hz Çift Shelf (Split Tilt)** katı ve **Analog.Man Pro Mod** (düşük gürültülü OPA2134 headroom, film kapasitör temizliği) karakterini temel alan tamamen algoritmik gerçek zamanlı VST3 eklentisi.

## Özellikler
- **Gerçek Paralel Gyrator Köprüsü (ZDF TPT SVF):** Statik IR değil; gerçek zamanlı orantılı Q (*proportional-Q*) ve komşu bant etkileşimi (`100, 200, 400, 800, 1.6k, 3.2k, 6.4k Hz`, `±15 dB`).
- **666 Hz Split Shelf (`<666` / `666>`):** Cytomic TPT SVF Butterworth (`Q = 0.7071`) birbirini tamamlayan çift raf EQ. Sol sürgü 666 Hz altını, sağ sürgü 666 Hz üstünü bağımsız olarak `±15 dB` kaldırıp indirir; ters yönlü hareketle 666 Hz ekseninde kusursuz bir tilt EQ görevi görür.
- **PRO 18V / VINT 9V Modu:** Ultra temiz OPA2134 Pro Mod tavanı veya zorlandığında hafif analog sıcaklığı veren 9V op-amp karakteri.
- **2x Oversampling + Mono/Stereo Destek:** Hem amfi öncesi (Pre) mono gitar kanallarında hem amfi/kabin sonrası (Post) stereo yollarda sıfır aliasing ile çalışır.

## GitHub'da Güncelleme ve Derleme
1. Mevcut `BarloGE7Pro` reponuzda **`CMakeLists.txt`** ve **`Source/`** klasöründeki dosyaları bu paketteki yenileriyle değiştirip commit edin.
2. **Actions** sekmesinde otomatik başlayan derleme yeşil tik olunca **Artifacts**'ten yeni `.vst3` paketini indirip `C:\Program Files\Common Files\VST3\` içindeki eskisinin üzerine kopyalayın.

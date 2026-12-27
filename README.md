# Dr. Barlo GE-7 Pro (Windows 64-bit VST3)

Boss GE-7 aktif paralel **gyrator** topolojisi ve **Analog.Man Pro Mod** (düşük gürültülü OPA2134 headroom, film kapasitör temizliği) karakterini temel alan, tamamen algoritmik gerçek zamanlı VST3 eklentisi.

## Özellikler
- **Gerçek Paralel Gyrator Köprüsü (ZDF TPT SVF):** Statik IR değil; gerçek zamanlı orantılı Q (*proportional-Q*) ve komşu bant etkileşimi.
- **7 Klasik GE-7 Bandı + Level:** `100, 200, 400, 800, 1.6k, 3.2k, 6.4k Hz` (`±15 dB`) ve `±15 dB` çıkış seviyesi (çift tıkla `0 dB`'ye sıfırlar).
- **PRO 18V / VINT 9V Modu:** Ultra temiz OPA2134 Pro Mod tavanı veya zorlandığında hafif analog sıcaklığı veren 9V op-amp karakteri.
- **2x Oversampling + Mono/Stereo Destek:** Hem amfi öncesi (Pre) mono gitar kanallarında hem amfi/kabin sonrası (Post) stereo yollarda sıfır aliasing ile çalışır.

## Bilgisayara Hiçbir Şey Kurmadan `.vst3` Derleme (GitHub Actions)
1. [github.com](https://github.com) üzerinde ücretsiz bir hesap açıp yeni bir repo oluşturun (örn. `BarloGE7Pro`).
2. Bu ZIP içindeki tüm dosya ve klasörleri (`.github`, `Source`, `CMakeLists.txt`, `README.md`) reponun ana dizinine yükleyin.
3. GitHub'da **Actions** sekmesine tıklayın; `Build Barlo GE-7 Pro (Windows 64-bit VST3)` otomatik çalışacaktır (~3-5 dk).
4. İşlem yeşil tik olunca içine girip alttaki **Artifacts** bölümünden `BarloGE7Pro-Windows-x64-VST3.zip` dosyasını indirin.
5. ZIP'ten çıkan `Barlo GE-7 Pro.vst3` klasörünü `C:\Program Files\Common Files\VST3\` içine kopyalayıp Cubase'i açın.

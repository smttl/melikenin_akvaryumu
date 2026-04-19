# 🐠 ESP32 Akvaryum & Akıllı Masa Saati

Wi-Fi ağına (NTP) ya da donanımsal saat modülüne (RTC) ihtiyaç duymadan, %100 yerel yazılım algoritmalarıyla çalışan, yüksek güç tasarrufu odaklı ve animasyonlu 2D ESP32 masaüstü görüntü projesi. 

## ✨ Özellikler

- **3 Farklı Görsel Ekran Modu:**
  1. **Akvaryum:** Fizik tabanlı çarpışma algılamalı balıklar, sinüs dalgası şeklinde inip çıkarak yüzen LED aydınlatmalı denizanaları, etkileşimli hazine sandığı ve planktonlar.
  2. **Optik Sonsuz Ayna (Infinity-Mirror) Dijital Saat:** Hiçbir font dosyasına ihtiyaç duymadan matematikle çizilmiş dev 7 segment dijital saat. Projelere özel olarak **(320 - X) Ayna yansıması (Mirror) desteği** barındırır. Aynanın arkasına konulduğunda doğrudan doğru düzende gözükmesi için tersyüz olarak çalışır.
  3. **Yüzen Ördekler (Gölet Animasyonu):** Dinamik su dalgaları üzerinde salınan rastgele ördek sürüsü. **Gece/Gündüz Döngüsüne** bağlı olarak gökyüzü rengi kararır ve Güneş yerini Hilal'e bırakır.
- **Yazılımsal Millis Saati:** Herhangi bir dış donanıma veya ağa bağlı olmadan yalnızca işlemcinin gecikme sayacını kullanarak (`millis()`) inanılmaz düşük sapmayla saat takibi yapar.
- **Ekran Koruyucu (Deep Sleep):** Cihazla 60 saniye boyunca etkileşime girilmezse pikselleri siyaha boyamakla kalmaz, ekranın **Arka Aydınlatmasını (Backlight)** fiziksel olarak keser ve TFT Sürücüsünü **Uyku (SLEEP)** moduna geçirerek muazzam bir güç tasarrufu sağlar.
- **Hafif ve Hızlı:** Hiçbir büyük Font (.h) dosyası barındırmaz, hafıza taşmasına sebep olmaz. Tüm pikseller, özel tasarlanmış 5x7 donanımsal renk matrislerinden dinamik olarak kazınır.
- **Profesyonel Debounce Korumalı Arayüz:** Yalnızca 2 basit butonla menüler arasında sinyal kirliliği (Noise) olmadan çok rahat ve seçili haneyi harika bir kırmızıyla vurgulayarak zaman ayarlanmasına olanak tanır.

## 🛠 Donanım Konfigürasyonu & Pin Bağlantıları

Bu proje ESP32 standart (NodeMCU/WROOM) geliştirme kartları ve `TFT_eSPI` kütüphanesi için tasarlanmıştır.

### Pin Haritası
| Bileşen | ESP32 Pini | Görevi |
| :--- | :--- | :--- |
| **TFT Işık (Backlight)** | `Pin 27` | Güç tasarruflu uyku modu için LED kesme kontrolü |
| **Ekran Değiştir (Mod)** | `Pin 32` | Akvaryum, Saat ve Ördek ekranları arasında geçiş yapar. Uykudaysa ekranı uyandırır. |
| **Saat Seçim / Ayar** | `Pin 19` | Saati ayarlamak için menüyü numaralar (Saat > Dakika > Gün vb.) arasında dolaştırır. |
| **Değer Artırma (+1)** | `Pin 25` | Seçili durumdaki kırmızı hanenin sayısını bir artırır. |

*(Koddaki tüm butonlar `INPUT_PULLUP` olarak tanımlanmıştır. Buton bacaklarının yalnızca biri Pin'e, diğeri ise GND'ye [Topraklama] bağlanmalıdır.)*

> **Not:** Floating pin (Havada asılı kalan manyetik parazit) hatalarını önlemek amacıyla Hall Sensor (Mıknatıs) sensörü kodu yazılımsal olarak devre dışı bırakılmıştır.

## 🔌 Nasıl Kurulur?

1. Arduino IDE üzerinden (Kütüphane Yöneticisi) [TFT_eSPI](https://github.com/Bodmer/TFT_eSPI) kütüphanesini indirin.
2. `TFT_eSPI` klasörü içindeki `User_Setup.h` dosyasını kendi ekranınıza (Örn: ili9341, ST7789 Miso/Mosi pinleriniz) göre yapılandırın.
3. Repodaki `akv.ino` dosyasını derleyip ESP32'nize yükleyin.

## 🎮 Nasıl Kullanılır?

- **Başlangıç:** Sistem açıldığında saat `00:00` olarak ve ortam "gündüz" varsayılarak başlar.
- **Saat Ayarlama:**
  - **Pin 19** (Seçim) butonuna basın. Saat hanesi parlak kırmızıya (`0xF800`) dönerek ayar moduna geçtiğinizi belli edecektir.
  - **Pin 25** (Artır) ile sayıları yükseltebilirsiniz.
  - Tekrar **Pin 19**'a basarak sırasıyla Dakika, Gün, Ay ve Yıl ayarlarına atlayabilirsiniz. Yıl'dan sonra menü çıkışı yapılır ve saat takibi belirlediğiniz o yeni saniyeden oynamaya devam eder.
- **Ekran Koruyucu (Uyku):** Ekran açıkken veya ayarlama menüsündeyken, işlem yapmadan 60 saniye beklerseniz TFT ekran tamamen kapanır ve tasarrufa geçer. İstediğiniz bir an cihazı görmek için herhangi bir düğmeye dokunmanız (GND kısa devresi tetiklemeniz) onu tam bıraktığınız o saniyede bir şimşek misali uyandıracaktır.

## 📄 Lisans
Açık kaynak kodlu ve ücretsizdir. Kullanım ve değişiklikte bulunmak serbesttir. Oluşturduğunuz aynalı veya eğlenceli muhafazaların fotoğraflarını çekip paylaşmaktan çekinmeyin!

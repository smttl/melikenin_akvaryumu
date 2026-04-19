#include <TFT_eSPI.h>

TFT_eSPI tft = TFT_eSPI();

#define HALL_PIN 34
#define BUTTON_PIN 32 // Saat Moduna Geçiş (Fiziksel Düğme Pini)

// --- MANUEL SAAT AYAR BUTONLARI (2 BUTONLU ODAKLANILABİLİR SİSTEM) ---
#define BTN_SET_MOD 19 // Ayar Modu Seçici (Saat -> Dakika -> Gün vs.)
#define BTN_ARTTIR 25  // Seçili Değeri Artırır (+1)

const int balikSayisi = 15;
const int planktonSayisi = 25;
const int kabarcikSayisi = 20;

struct Balik {
  float x, y, hizX, hizY;
  int yonX, yonY, eskiX, eskiY;
  uint16_t renk;
  int boy;
  int tip; // 0: Normal, 1: Kuçuk Suru Baligi, 2: Buyuk Yavas Balik
  unsigned long geriDonusZamani;
  bool aktif;
};

struct Plankton {
  float x, y, hizY;
};

struct Kabarcik {
  float x, y, hizY;
};

struct Sandik {
  int x, y;
  bool acik;
  unsigned long sonHareketZamani;
  int beklemeSuresi;
};

struct DenizAnasi {
  float x, y;
  float hizX, hizY;
  float salinimZamani;
  int eskiX, eskiY;
  int boy;
  uint16_t renk;
};

Balik baliklar[balikSayisi];
Plankton planktonlar[planktonSayisi];
Kabarcik kabarciklar[kabarcikSayisi];

Sandik hazine = {240, 226, false, 0, 3000};
DenizAnasi denizAnasi = {160, 100, 0.4, -0.3,  0,
                         160, 100, 15,  0xFB2D}; // Gezici pembe saydam sarkaçlı

float suAkitisi = 0;
float eskiSuAkitisi = 0;

// --- MANUEL SAAT DEĞİŞKENLERİ ---
int gSaat = 9, gDakika = 0, gSaniye = 0;
int gGun = 5, gAy = 4, gYil = 2026;
unsigned long sonZamanTick = 0;

int aktifEkran = 0; // 0: Akvaryum, 1: Saat, 2: Şömine
bool butonOncekiDurum = HIGH;

// Ayar butonları için debounce ve Odaklanabilen Mod Parçacığı
int ayarModu = 0; // 0: Normal, 1: Saat, 2: Dakika, 3: Gün, 4: Ay, 5: Yıl
bool btnModOnceki = HIGH, btnArtirOnceki = HIGH;
unsigned long sonAyarButonZamani = 0;

// --- UYKU MODU (Ekran Koruyucu) ---
unsigned long sonHareketZamani = 0;
const unsigned long UYKU_SURESI = 360000; // 60 saniye inaktivite
bool uykuModu = false;
int uykuOncesiEkran = 0;

// 4. Ekran (Melike / Balon) tamamen iptal edildi.

// --- YÜZEN ÖRDEKLER (Gölet Animasyonu) ---
const int ordekSayisi = 5;
struct Ordek {
  float x, y;
  float hizX;
  int boy;
  uint16_t renk; // Gövde rengi
  bool sagaBakiyor;
  float salinimAcisi; // Dalga üzerinde inip çıkma efekti
  int eskiX, eskiY;
};
Ordek ordekler[ordekSayisi];
float goletDalgaZamani = 0; // Göl yüzeyinin dalgalanma hızı
bool ordekIlkCizim = true;
unsigned long sonButonZamani = 0;

void cizZeminDekorlari() {
  randomSeed(1453); // Kum tanelerinin her saniye karıncalanma yapmaması için
                    // zar sabitlenir

  // Zemin Kum/Çakıl Çizimi
  for (int i = 0; i < 400; i++) {
    int cx = random(0, 320);
    int cy = random(224, 240);
    uint16_t cRenk = (random(0, 2) == 0) ? 0x6284 : 0x8330;
    tft.drawPixel(cx, cy, cRenk);
    tft.drawPixel(cx + 1, cy, cRenk);
  }

  randomSeed(
      micros()); // Akvaryumun doğal rastgeleliğini (balık/baloncuk) geri yükle

  // Zemine Sabit Büyük Taşlar/Kayalar Ekleme
  tft.fillCircle(40, 236, 14, 0x4208); // Sol Kaya
  tft.fillCircle(45, 231, 9, 0x8410);
  tft.fillEllipse(200, 238, 28, 12, 0x39C7); // Orta Sağ Kaya
  tft.fillEllipse(195, 236, 18, 6, 0x632C);
  tft.fillCircle(280, 238, 15, 0x3186); // Tam Sağ Kaya
}

void setup() {
  pinMode(BUTTON_PIN,
          INPUT_PULLUP); // Dışarıdan veya içeriden topraklanacak düğme
  pinMode(15, OUTPUT);
  digitalWrite(15, LOW);
  pinMode(27, OUTPUT);
  digitalWrite(27, HIGH);
  pinMode(HALL_PIN, INPUT_PULLUP);

  tft.init();
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);

  cizZeminDekorlari();

  // İşlevsiz Donanımsal Saat Modülü (RTC) İPTAL EDİLDİ
  // Manuel saat ayar butonları (Dahili Direnç = Basıldığında GND'ye çekilir)
  pinMode(BTN_SET_MOD, INPUT_PULLUP);
  pinMode(BTN_ARTTIR, INPUT_PULLUP);

  uint16_t renkler[] = {0xFD20, 0x07FF, 0xF800, 0xF81F, 0xFFE0,
                        0x07E0, 0x7FFF, 0xFB2D, 0xF810, 0x0410};
  for (int i = 0; i < balikSayisi; i++) {
    resetBalik(i);
    baliklar[i].renk = renkler[i % 10];
  }

  for (int i = 0; i < planktonSayisi; i++) {
    planktonlar[i] = {(float)random(0, 320), (float)random(0, 224),
                      (float)(random(4, 12) / 10.0)};
  }

  for (int i = 0; i < kabarcikSayisi; i++) {
    kabarciklar[i] = {(float)random(0, 320), (float)random(100, 224),
                      (float)(random(10, 20) / 10.0)};
  }

  // Ördekleri Hazırlama
  uint16_t ordekRenkleri[] = {
      0xFFE0, 0xFFFF, 0xF800, 0xCE59,
      0x0520}; // Sarı, Beyaz, Kırmızımsı, Kum, Yeşilbaş ördek
  for (int i = 0; i < ordekSayisi; i++) {
    ordekler[i].x = random(20, 280);
    ordekler[i].y = 160 + random(0, 60);
    ordekler[i].boy = random(10, 15);
    ordekler[i].hizX = (random(5, 12) / 10.0) * (random(0, 2) == 0 ? 1 : -1);
    ordekler[i].sagaBakiyor = (ordekler[i].hizX > 0);
    ordekler[i].renk = ordekRenkleri[i % 5];
    ordekler[i].salinimAcisi = random(0, 314) / 100.0;
    ordekler[i].eskiX = (int)ordekler[i].x;
    ordekler[i].eskiY = (int)ordekler[i].y;
  }
}

// 7 Segment Dijital Rakam Çizim Fonksiyonu (Dinamik Boyutlandırma)
void cizRakam(int rakam, int x, int y, int w, int h, int t, uint16_t renk) {

  // Segment Dağılım Formatı: A, B, C, D, E, F, G
  bool seg[7] = {false};
  switch (rakam) {
  case 0:
    seg[0] = 1;
    seg[1] = 1;
    seg[2] = 1;
    seg[3] = 1;
    seg[4] = 1;
    seg[5] = 1;
    seg[6] = 0;
    break;
  case 1:
    seg[0] = 0;
    seg[1] = 1;
    seg[2] = 1;
    seg[3] = 0;
    seg[4] = 0;
    seg[5] = 0;
    seg[6] = 0;
    break;
  case 2:
    seg[0] = 1;
    seg[1] = 1;
    seg[2] = 0;
    seg[3] = 1;
    seg[4] = 1;
    seg[5] = 0;
    seg[6] = 1;
    break;
  case 3:
    seg[0] = 1;
    seg[1] = 1;
    seg[2] = 1;
    seg[3] = 1;
    seg[4] = 0;
    seg[5] = 0;
    seg[6] = 1;
    break;
  case 4:
    seg[0] = 0;
    seg[1] = 1;
    seg[2] = 1;
    seg[3] = 0;
    seg[4] = 0;
    seg[5] = 1;
    seg[6] = 1;
    break;
  case 5:
    seg[0] = 1;
    seg[1] = 0;
    seg[2] = 1;
    seg[3] = 1;
    seg[4] = 0;
    seg[5] = 1;
    seg[6] = 1;
    break;
  case 6:
    seg[0] = 1;
    seg[1] = 0;
    seg[2] = 1;
    seg[3] = 1;
    seg[4] = 1;
    seg[5] = 1;
    seg[6] = 1;
    break;
  case 7:
    seg[0] = 1;
    seg[1] = 1;
    seg[2] = 1;
    seg[3] = 0;
    seg[4] = 0;
    seg[5] = 0;
    seg[6] = 0;
    break;
  case 8:
    seg[0] = 1;
    seg[1] = 1;
    seg[2] = 1;
    seg[3] = 1;
    seg[4] = 1;
    seg[5] = 1;
    seg[6] = 1;
    break;
  case 9:
    seg[0] = 1;
    seg[1] = 1;
    seg[2] = 1;
    seg[3] = 1;
    seg[4] = 0;
    seg[5] = 1;
    seg[6] = 1;
    break;
  }

  uint16_t bg =
      TFT_BLACK; // Sönen segmentler siyahla silinir (Ekran titremesini önler)

  // Segmentleri basma (Ayna Görüntüsü / X Invert Modu: 320 - x - w)
  // Ekranın ayna karşısında düz okunması için tüm segmentler ve rakam konumları
  // X ekseninde ters çevrildi.
  tft.fillRect(320 - x - w + t, y, w - 2 * t, t, seg[0] ? renk : bg);     // A
  tft.fillRect(320 - x - w, y + t, t, h / 2 - t, seg[1] ? renk : bg);     // B
  tft.fillRect(320 - x - w, y + h / 2, t, h / 2 - t, seg[2] ? renk : bg); // C
  tft.fillRect(320 - x - w + t, y + h - t, w - 2 * t, t,
               seg[3] ? renk : bg);                                       // D
  tft.fillRect(320 - x - t, y + h / 2, t, h / 2 - t, seg[4] ? renk : bg); // E
  tft.fillRect(320 - x - t, y + t, t, h / 2 - t, seg[5] ? renk : bg);     // F
  tft.fillRect(320 - x - w + t, y + h / 2 - t / 2, w - 2 * t, t,
               seg[6] ? renk : bg); // G
}

// ----------------------------------------------------
// BYPASS: ÖZEL PİKSEL YAZI MOTORU (Font Kütüphanesi Bozukluğu İçin)
// İhtiyaç duyulan A-Z ve 0-9 harflerinin 5x7 piksel matris haritası (Cihazın
// fonta ihtiyacı olmaz!)
const uint8_t OzelFont[17][7] = {
    {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, // A (0)
    {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}, // D (1)
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}, // E (2)
    {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0E}, // G (3)
    {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}, // I (4)
    {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}, // K (5)
    {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}, // L (6)
    {0x11, 0x1B, 0x15, 0x11, 0x11, 0x11, 0x11}, // M (7)
    {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}, // N (8)
    {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, // O (9)
    {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}, // R (10)
    {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}, // S (11)
    {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}, // T (12)
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, // U (13)
    {0x11, 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04}, // Y (14)
    {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}, // 5 (15)
    {0x04, 0x04, 0x04, 0x04, 0x00, 0x00, 0x04}  // ! (16)
};

int bulOzelHarfIndex(char c) {
  if (c == 'A')
    return 0;
  if (c == 'D')
    return 1;
  if (c == 'E')
    return 2;
  if (c == 'G')
    return 3;
  if (c == 'I')
    return 4;
  if (c == 'K')
    return 5;
  if (c == 'L')
    return 6;
  if (c == 'M')
    return 7;
  if (c == 'N')
    return 8;
  if (c == 'O')
    return 9;
  if (c == 'R')
    return 10;
  if (c == 'S')
    return 11;
  if (c == 'T')
    return 12;
  if (c == 'U')
    return 13;
  if (c == 'Y')
    return 14;
  if (c == '5')
    return 15;
  if (c == '!')
    return 16;
  return -1;
}

// Cümle genişliğini hesaplar (Ekranda tam ortalamak için matematik)
int getKelimeGenislik(String metin, int pBoyut) {
  int w = 0;
  for (int i = 0; i < metin.length(); i++) {
    w += (metin[i] == ' ') ? (4 * pBoyut) : (6 * pBoyut);
  }
  return w; // Toplam piksel genişliği
}

// Metni ekrana pikselleri kutucuk şeklinde basarak çizer (Fontsuz Mükemmel
// Yazı)
void cizPikselKelime(String metin, int merkezX, int y, int pBoyut,
                     uint16_t renk) {
  int gecerliX = merkezX - (getKelimeGenislik(metin, pBoyut) / 2);

  for (int i = 0; i < metin.length(); i++) {
    char c = metin[i];
    if (c == ' ') {
      gecerliX += 4 * pBoyut; // Boşluk
      continue;
    }
    int idx = bulOzelHarfIndex(c);
    if (idx != -1) { // Harf bulunduysa piksellerini dikdörtgenle çiz
      for (int row = 0; row < 7; row++) {
        uint8_t bits = OzelFont[idx][row];
        for (int col = 0; col < 5; col++) {
          if (bits & (1 << (4 - col))) {
            tft.fillRect(gecerliX + col * pBoyut, y + row * pBoyut, pBoyut,
                         pBoyut, renk);
          }
        }
      }
    }
    gecerliX += 6 * pBoyut; // Sonraki harfe atla
  }
}
// ----------------------------------------------------

// Tam Ekran dev dijital saat çizimi
void cizSaatEkrani(bool zorlaCiz = false) {
  static int oncekiSaniye = -1;

  // Saniye değişince ekranı titretmeden SADECE rakamların üzerini yeniliyoruz
  if (zorlaCiz || oncekiSaniye != gSaniye) {
    if (zorlaCiz) {
      tft.fillScreen(
          TFT_BLACK); // Sadece düğmeye ilk basıldığında 1 kere siyahla
      tft.drawRoundRect(10, 20, 300, 180, 10, 0x8410); // Çerçeve çiz
    }
    oncekiSaniye = gSaniye;

    // 1. SAAT VE DAKİKA VE SANİYE CİZİMLERİ (HH:MM:SS)
    uint16_t cTime = 0x07FF; // Turkuaz
    uint16_t cSec = 0xFFE0;  // Sarımsı (Saniyeler belli olsun diye)
    int yT = 35;             // Saat Dikey Konumu

    // Ayar Modu Vurgulamaları (Seçili rakam Parlak Kırmızı olur, kullanıcı
    // nerede olduğunu anlar)
    uint16_t cSaat = (ayarModu == 1) ? 0xF800 : cTime;
    uint16_t cDakika = (ayarModu == 2) ? 0xF800 : cTime;

    // Yıl, Ay, Gün renkleri (Beyaz, seçiliyken Kırmızı)
    uint16_t cDate = 0xFFFF;
    uint16_t cGun = (ayarModu == 3) ? 0xF800 : cDate;
    uint16_t cAy = (ayarModu == 4) ? 0xF800 : cDate;
    uint16_t cYil = (ayarModu == 5) ? 0xF800 : cDate;

    // Saat (HH)
    cizRakam(gSaat / 10, 25, yT, 30, 60, 5, cSaat);
    cizRakam(gSaat % 10, 63, yT, 30, 60, 5, cSaat);

    // Nokta 1 (Ayna Yansıması: 320 - 101)
    tft.fillCircle(219, yT + 15, 3, cTime);
    tft.fillCircle(219, yT + 45, 3, cTime);

    // Dakika (MM)
    cizRakam(gDakika / 10, 111, yT, 30, 60, 5, cDakika);
    cizRakam(gDakika % 10, 149, yT, 30, 60, 5, cDakika);

    // Nokta 2 (Ayna Yansıması: 320 - 187)
    tft.fillCircle(133, yT + 15, 3, cSec);
    tft.fillCircle(133, yT + 45, 3, cSec);

    // Saniye (SS)
    cizRakam(gSaniye / 10, 197, yT, 30, 60, 5, cSec);
    cizRakam(gSaniye % 10, 235, yT, 30, 60, 5, cSec);

    // 2. TARİH CİZİMLERİ (Genelde "Gün.Ay.Yıl" formatındadır)
    int yD = 125; // Tarih Dikey Konumu

    // Gün (DD)
    cizRakam(gGun / 10, 60, yD, 18, 36, 4, cGun);
    cizRakam(gGun % 10, 84, yD, 18, 36, 4, cGun);

    tft.fillRect(210, yD + 30, 4, 4,
                 cDate); // Ayırıcı Nokta (Ayna Yansıması: 320-106-4 = 210)

    // Ay (MM)
    cizRakam(gAy / 10, 116, yD, 18, 36, 4, cAy);
    cizRakam(gAy % 10, 140, yD, 18, 36, 4, cAy);

    tft.fillRect(154, yD + 30, 4, 4,
                 cDate); // Ayırıcı Nokta (Ayna Yansıması: 320-162-4 = 154)

    // Yıl (YYYY)
    cizRakam(gYil / 1000, 172, yD, 18, 36, 4, cYil);
    cizRakam((gYil / 100) % 10, 196, yD, 18, 36, 4, cYil);
    cizRakam((gYil / 10) % 10, 220, yD, 18, 36, 4, cYil);
    cizRakam(gYil % 10, 244, yD, 18, 36, 4, cYil);
  }
}

void resetBalik(int i) {
  baliklar[i].tip = random(0, 10); // 0-6: Normal, 7-8: Kucuk, 9: Buyuk

  if (baliklar[i].tip == 9) { // Büyük Vatoz/Çöpçü Tarzı
    baliklar[i].boy = random(20, 28);
    baliklar[i].hizX = (random(2, 5) / 10.0); // Çok yavaş
    baliklar[i].hizY = (random(1, 2) / 10.0);
    // Kayaların çok daha üstüne (Maks Y=190) doğsun
    baliklar[i].y = random(170, 190);
  } else if (baliklar[i].tip >= 7) { // Küçük Sürü Balığı
    baliklar[i].boy = random(6, 10);
    baliklar[i].hizX = (random(8, 16) / 10.0); // Hızlı
    baliklar[i].hizY = (random(1, 3) / 10.0);
    baliklar[i].y = random(20, 150);
  } else { // Normal Balık
    baliklar[i].boy = random(12, 16);
    baliklar[i].hizX = (random(5, 12) / 10.0);
    baliklar[i].hizY = (random(1, 4) / 10.0);
    baliklar[i].y = random(30, 160);
  }

  baliklar[i].yonX = (random(0, 2) == 0) ? 1 : -1;
  baliklar[i].yonY = (random(0, 2) == 0) ? 1 : -1;
  baliklar[i].x = (baliklar[i].yonX == 1) ? -50 : 370;
  baliklar[i].aktif = true;
}

void cizDetayliBitki(int x, int y, int h, uint16_t renk, float salinim) {
  int oncekiX = x;
  int oncekiY = y;
  int segmentSayisi = h / 5;

  for (int i = 1; i <= segmentSayisi; i++) {
    float oran = (float)i / segmentSayisi;
    int gecerliY = y - (int)(h * oran);
    float aci = salinim + (oran * 2.5);
    int gecerliX = x + (int)(sin(aci) * (h * 0.3 * oran * oran));

    tft.drawLine(oncekiX, oncekiY, gecerliX, gecerliY, renk);

    if (i % 2 == 0) {
      int yaprakX1 = gecerliX - 4 - (int)(sin(aci) * 2);
      int yaprakY1 = gecerliY - 3;
      tft.drawLine(gecerliX, gecerliY, yaprakX1, yaprakY1, renk);

      int yaprakX2 = gecerliX + 4 - (int)(sin(aci) * 2);
      int yaprakY2 = gecerliY - 3;
      tft.drawLine(gecerliX, gecerliY, yaprakX2, yaprakY2, renk);
    }
    oncekiX = gecerliX;
    oncekiY = gecerliY;
  }
}

void cizIskeletCicek(int x, int y, int h, uint16_t renk, float salinim) {
  int oncekiX = x;
  int oncekiY = y;
  int segmentSayisi = h / 5;

  for (int i = 1; i <= segmentSayisi; i++) {
    float oran = (float)i / segmentSayisi;
    int gecerliY = y - (int)(h * oran);
    float aci = salinim + (oran * 2.0);
    int gecerliX = x + (int)(sin(aci) * (h * 0.25 * oran));

    tft.drawLine(oncekiX, oncekiY, gecerliX, gecerliY, renk);
    oncekiX = gecerliX;
    oncekiY = gecerliY;
  }

  tft.fillCircle(oncekiX, oncekiY, 2, renk);
  tft.drawLine(oncekiX, oncekiY, oncekiX - 4, oncekiY - 6, renk);
  tft.drawLine(oncekiX, oncekiY, oncekiX + 4, oncekiY - 6, renk);
  tft.drawLine(oncekiX, oncekiY, oncekiX, oncekiY - 8, renk);
}

// --- 2. EKRAN: GÖLET VE ÖRDEKLER ANIMASYONU ---
void cizOrdekEkrani() {
  bool gunduz = (gSaat >= 6 && gSaat < 19);
  uint16_t gokyuzuRenk = gunduz ? 0x3DDF : 0x0011;
  uint16_t suRenk = 0x03FF;

  if (ordekIlkCizim) {
    tft.fillScreen(gokyuzuRenk);

    // Güneş veya Ay
    if (gunduz) {
      tft.fillCircle(260, 40, 25, 0xFFE0); // Güneş
    } else {
      tft.fillCircle(260, 40, 20, 0xFFFF);      // Ay
      tft.fillCircle(250, 35, 15, gokyuzuRenk); // Hilal efekti
    }

    // Arka Plan Dağlar / Tepeler
    tft.fillTriangle(0, 150, 80, 70, 160, 150, 0x2124); // Koyu yeşil tepe
    tft.fillTriangle(100, 150, 200, 50, 320, 150, 0x18C3);

    // Gölet Suyu
    tft.fillRect(0, 140, 320, 100, suRenk); // Açık mavi su

    ordekIlkCizim = false;
  }

  goletDalgaZamani += 0.05;

  // Eski Su Dalgalarını Sil ve Yenilerini Çiz
  for (int i = 0; i < 320; i += 40) {
    int eskiDalgaY = 145 + (int)(sin(goletDalgaZamani - 0.05 + i * 0.1) * 4);
    tft.drawLine(i, eskiDalgaY, i + 15, eskiDalgaY, suRenk);

    int yeniDalgaY = 145 + (int)(sin(goletDalgaZamani + i * 0.1) * 4);
    tft.drawLine(i, yeniDalgaY, i + 15, yeniDalgaY, TFT_WHITE);
  }

  // Ördekleri Çiz ve Hareket Ettir
  for (int i = 0; i < ordekSayisi; i++) {

    // 1. ESKİ ÖRDEĞİ SİL (Su Rengi ile doldur)
    int eskiY =
        ordekler[i].eskiY +
        (int)(sin(goletDalgaZamani - 0.05 + ordekler[i].salinimAcisi) * 3);
    int cxEski = ordekler[i].eskiX;
    int b = ordekler[i].boy;

    // Ördeğin kapladığı alanı kapsayan temizleme kutusu
    tft.fillRect(cxEski - b - (b / 1.2), eskiY - b - 2, (b * 3) + 7,
                 (b * 2) + 5, suRenk);

    // 2. YENİ KOORDİNATLARI HESAPLA ve KAYDET
    ordekler[i].eskiX = (int)ordekler[i].x;
    ordekler[i].eskiY = (int)ordekler[i].y;

    ordekler[i].x += ordekler[i].hizX;

    if (ordekler[i].x > 360) {
      ordekler[i].x = -40;
      ordekler[i].y = 150 + random(0, 60);
    } else if (ordekler[i].x < -40) {
      ordekler[i].x = 360;
      ordekler[i].y = 150 + random(0, 60);
    }

    int dalgalanmaY =
        (int)(sin(goletDalgaZamani + ordekler[i].salinimAcisi) * 3);
    int gecerliY = (int)ordekler[i].y + dalgalanmaY;
    int cx = (int)ordekler[i].x;

    // 3. YENİ ÖRDEĞİ ÇİZ
    // Gövde (Eliptik veya Yuvarlak Hatlı Dikdörtgen)
    tft.fillRoundRect(cx - b, gecerliY, b * 2, b, b / 2, ordekler[i].renk);

    // Kafa
    int kafaX = ordekler[i].sagaBakiyor ? (cx + b / 2) : (cx - b / 2 - b / 1.5);
    tft.fillCircle(kafaX + b / 3, gecerliY - b / 2, b / 1.5, ordekler[i].renk);

    // Göz
    int gozX = ordekler[i].sagaBakiyor ? (kafaX + b / 1.5) : (kafaX);
    tft.fillCircle(gozX, gecerliY - b / 1.5, 2, TFT_BLACK);

    // Gaga
    int gagaX = ordekler[i].sagaBakiyor ? (kafaX + b / 1.2) : (kafaX - b / 1.5);
    uint16_t gRenk = 0xFC00; // Turuncu gaga
    tft.fillRoundRect(gagaX, gecerliY - b / 2, b, b / 2.5, 2, gRenk);
  }

  delay(30); // Animasyon Hızı
}

// İptal edilen Melike Fonksiyonu Alanı

// --- SAAT İLERLETME VE YENİ DÜĞMELER OKUMA MOTORU ---
void saatiIlerlet() {
  // 1 Saniyelik Tik Sayacı
  if (millis() - sonZamanTick >= 1000) {
    sonZamanTick += 1000;
    gSaniye++;
    if (gSaniye >= 60) {
      gSaniye = 0;
      gDakika++;
      if (gDakika >= 60) {
        gDakika = 0;
        gSaat++;
        if (gSaat >= 24) {
          gSaat = 0;
          gGun++;
          if (gGun > 31) { // Basit Ay hesabı
            gGun = 1;
            gAy++;
            if (gAy > 12) {
              gAy = 1;
              gYil++;
            }
          }
        }
      }
    }
  }

  // Buton Okumaları (Statik Zamanlayıcılı Kusursuz Debounce)
  static unsigned long sonModZamani = 0;
  static unsigned long sonArtirZamani = 0;

  bool okumaMod = (digitalRead(BTN_SET_MOD) == LOW);
  bool okumaArtir = (digitalRead(BTN_ARTTIR) == LOW);

  // Mod Değiştirme Butonu (0 -> 1 -> 2 -> 3 -> 4 -> 5 -> 0)
  if (okumaMod && !btnModOnceki && (millis() - sonModZamani > 250)) {
    sonModZamani = millis();
    sonHareketZamani = millis(); // Cihazı uyanık tut / Uyandır

    if (uykuModu) {
      uykuModu = false;
      digitalWrite(27, HIGH);       // Işığı aç
      tft.writecommand(TFT_DISPON); // Ekran panelini uyandır
      aktifEkran = uykuOncesiEkran;
      tft.fillScreen(TFT_BLACK);
      if (aktifEkran == 0)
        cizZeminDekorlari();
      else if (aktifEkran == 1)
        cizSaatEkrani(true);
      else if (aktifEkran == 2)
        ordekIlkCizim = true;
    } else {
      ayarModu = (ayarModu + 1) % 6;
      if (ayarModu > 0)
        aktifEkran = 1;
      if (aktifEkran == 1)
        cizSaatEkrani(true);
    }
  }

  // Seçili Değeri Artırma Butonu
  if (okumaArtir && !btnArtirOnceki && (millis() - sonArtirZamani > 200)) {
    sonArtirZamani = millis();
    sonHareketZamani = millis(); // Cihazı uyanık tut / Uyandır

    if (uykuModu) {
      uykuModu = false;
      digitalWrite(27, HIGH);       // Işığı aç
      tft.writecommand(TFT_DISPON); // Ekran panelini uyandır
      aktifEkran = uykuOncesiEkran;
      tft.fillScreen(TFT_BLACK);
      if (aktifEkran == 0)
        cizZeminDekorlari();
      else if (aktifEkran == 1)
        cizSaatEkrani(true);
      else if (aktifEkran == 2)
        ordekIlkCizim = true;
    } else {
      if (ayarModu == 1) {
        gSaat = (gSaat + 1) % 24;
      } else if (ayarModu == 2) {
        gDakika = (gDakika + 1) % 60;
      } else if (ayarModu == 3) {
        gGun++;
        if (gGun > 31)
          gGun = 1;
      } else if (ayarModu == 4) {
        gAy++;
        if (gAy > 12)
          gAy = 1;
      } else if (ayarModu == 5) {
        gYil++;
      }

      if (ayarModu > 0)
        gSaniye = 0; // Ayar yapılırken saniye sıfırlanır
      if (aktifEkran == 1)
        cizSaatEkrani(true);
    }
  }

  btnModOnceki = okumaMod;
  btnArtirOnceki = okumaArtir;
}

void loop() {
  // --- MANUEL ZAMANLAYICI VE AYARLAMALAR ---
  saatiIlerlet();

  // --- DÜĞME İLE EKRAN GEÇİŞİ (Debounce Kontrolü) ---
  bool butonMevcutDurum = digitalRead(BUTTON_PIN);
  if (butonMevcutDurum == LOW && butonOncekiDurum == HIGH &&
      (millis() - sonButonZamani) > 200) {

    sonHareketZamani = millis(); // Uyandır / Açık tut
    sonButonZamani = millis();

    if (uykuModu) {
      uykuModu = false;
      digitalWrite(27, HIGH);       // Işığı aç
      tft.writecommand(TFT_DISPON); // Ekran panelini uyandır
      aktifEkran = uykuOncesiEkran;
      tft.fillScreen(TFT_BLACK);
      if (aktifEkran == 0)
        cizZeminDekorlari();
      else if (aktifEkran == 1)
        cizSaatEkrani(true);
      else if (aktifEkran == 2)
        ordekIlkCizim = true;
    } else {
      // Modu 0 (Akvaryum), 1 (Saat), 2 (Şömine) arasında döngüye sok!
      aktifEkran = (aktifEkran + 1) % 3;
      tft.fillScreen(TFT_BLACK); // Ekran geçişinde bir kere temizle ki
                                 // grafikler karışmasın

      if (aktifEkran == 0) {
        cizZeminDekorlari(); // Akvaryuma dönüyorsak zemin zorla basılsın
      } else if (aktifEkran == 1) {
        cizSaatEkrani(true);
      } else if (aktifEkran == 2) {
        ordekIlkCizim = true;
      }
    }
  }
  butonOncekiDurum = butonMevcutDurum;

  // ESP32'de Pin 34 (HALL_PIN) Giriş Pini olarak dahili Pull-Up barındırmaz!
  // (Floating Pin Hatası) Ek devrede direnç olmadığı için çevresel gürültüler
  // pini düşük(LOW) okutarak "Mıknatıs Var" sandırıp ekranı uyanık tutuyor ve
  // balıkları yukarı uçuruyordu. Şimdilik İPTAL edilip, statik False'a alındı.
  bool miknatisVar = false; // (digitalRead(HALL_PIN) == LOW);
  if (miknatisVar) {
    sonHareketZamani = millis(); // Mıknatıs uykuyu böler ve cihazı uyanık tutar
    if (uykuModu) {
      uykuModu = false;
      digitalWrite(27, HIGH);       // Işığı aç
      tft.writecommand(TFT_DISPON); // Ekran panelini uyandır
      aktifEkran = uykuOncesiEkran;
      tft.fillScreen(TFT_BLACK);
      if (aktifEkran == 0)
        cizZeminDekorlari();
      else if (aktifEkran == 1)
        cizSaatEkrani(true);
      else if (aktifEkran == 2)
        ordekIlkCizim = true;
    }
  }

  // --- UYKU MODU KONTROLÜ ---
  if (!uykuModu && (millis() - sonHareketZamani > UYKU_SURESI)) {
    uykuModu = true;
    uykuOncesiEkran = aktifEkran;
    ayarModu = 0; // Uykuya geçilirse yarım kalan ayar arayüzü resetlenir
    tft.fillScreen(
        TFT_BLACK); // Ekranı tamamen karart (Pixelleri koru, Enerji tasarrufu)
    digitalWrite(27, LOW);         // Aydınlatmayı tamamen kapat
    tft.writecommand(TFT_DISPOFF); // Ekran sürücüsünü Derin Uykuya (Sleep) al
  }

  if (uykuModu) {
    delay(50); // İşlemciyi dinlendir
    return;    // Uyku modundayken aşağıdaki çizim kodlarının hiçbirini işletme
               // (Tasarruf ve FPS koruması)
  }

  // --- Modlara Göre Çizim Dağıtımı (Kilit Mekanizması) ---
  if (aktifEkran == 1) {
    cizSaatEkrani(); // Saat rotini. Akvaryum veya Ateş durur.
    delay(50);
    return;
  } else if (aktifEkran == 2) {
    cizOrdekEkrani(); // Yüzen ördekler gölet rotini.
    return;
  }

  // --- AKVARYUM MODU (aktifEkran == 0) ---
  eskiSuAkitisi = suAkitisi;
  suAkitisi += 0.048; // %20 daha yavas (0.06 di)

  for (int i = 0; i < balikSayisi; i++) {
    if (baliklar[i].aktif) {
      // Silme kutusunu (fillRect) balığın tipine ve boyutuna göre hesaplıyoruz.
      int silmeGenislik, silmeYukseklik, silmeXOffset, silmeYOffset;

      if (baliklar[i].tip == 9) {
        // Büyük yayvan dip balığı (Bıyıklar ve geniş kuyruk için ekstra pay)
        silmeGenislik = (baliklar[i].boy * 4) + 10;
        silmeYukseklik = (baliklar[i].boy * 2) + 15;
        silmeXOffset = (baliklar[i].boy * 2) + 5;
        silmeYOffset = baliklar[i].boy + 7;
      } else if (baliklar[i].tip >= 7) {
        // Küçük sürü balığı (Sivri, çok hızlı olduğu için genişlik artırıldı)
        silmeGenislik = (baliklar[i].boy * 4);
        silmeYukseklik = baliklar[i].boy + 10;
        silmeXOffset = (baliklar[i].boy * 2);
        silmeYOffset = (baliklar[i].boy / 2) + 5;
      } else {
        // Normal (Orta boy) balık (Kuyruk, ağız efekti ve hafif titremeler için
        // tamamen genişletilmiş ve ortalanmış kutu)
        silmeGenislik = (baliklar[i].boy * 3) + 10;
        silmeYukseklik = baliklar[i].boy + 13;
        silmeXOffset = (baliklar[i].boy * 1.5) + 5;
        silmeYOffset = (baliklar[i].boy / 2) + 6;
      }

      tft.fillRect(baliklar[i].eskiX - silmeXOffset,
                   baliklar[i].eskiY - silmeYOffset, silmeGenislik,
                   silmeYukseklik, TFT_BLACK);

      baliklar[i].eskiX = (int)baliklar[i].x;
      baliklar[i].eskiY = (int)baliklar[i].y;
      baliklar[i].x += baliklar[i].hizX * baliklar[i].yonX;
      baliklar[i].y +=
          (miknatisVar ? -2.0 : baliklar[i].hizY * baliklar[i].yonY);

      if (baliklar[i].x < -80 || baliklar[i].x > 400) {
        baliklar[i].aktif = false;
        baliklar[i].geriDonusZamani = millis() + random(1000, 3000);
      }

      // Y ekseni sinirlari (Dip balıklarının ineceği maksimum derinlik taşları
      // silmemesi için 198'e sabitlendi)
      int maxY = (baliklar[i].tip == 9) ? 198 : 165;
      int minY = (baliklar[i].tip == 9) ? 165 : 20;

      if (baliklar[i].y > maxY || baliklar[i].y < minY)
        baliklar[i].yonY *= -1;

      // Çarpışma Engelleme / Sosyal Mesafe Algoritması
      for (int j = 0; j < balikSayisi; j++) {
        if (i != j && baliklar[j].aktif) {
          float mesafeX = abs(baliklar[i].x - baliklar[j].x);
          float mesafeY = abs(baliklar[i].y - baliklar[j].y);
          // Eger iki balik birbirine cok yaklasirsa Y yonlerini degistirerek
          // kacsinlar
          if (mesafeX < (baliklar[i].boy + 10) && mesafeY < 15) {
            baliklar[i].yonY *= -1;
            baliklar[j].yonY *= -1;
            // X ekseninde hizlica birbirinden uzaklasma efekti
            baliklar[i].x += (baliklar[i].yonX * 2.0);
            // Ayni yondelerse sadece y ekseninde sekerek kacarlar
          }
        }
      }

      if (baliklar[i].x > -25 && baliklar[i].x < 345) {
        int cx = (int)baliklar[i].x;
        int cy = (int)baliklar[i].y;
        int b = baliklar[i].boy;
        uint16_t r = baliklar[i].renk;

        // Balık Çizimi Geometrisi
        if (baliklar[i].tip >= 7 && baliklar[i].tip <= 8) {
          // Küçük ve ince sürü balığı
          tft.drawEllipse(cx, cy, b, b / 3, r);
        } else if (baliklar[i].tip == 9) {
          // Yayvan dip balığı
          tft.drawEllipse(cx, cy, b, b / 1.5, r);
          // Üzgün ağız/bıyık efekti
          int biyikX = (baliklar[i].yonX == 1) ? cx + (b / 2) : cx - (b / 2);
          tft.drawLine(biyikX, cy + 2, biyikX + (baliklar[i].yonX) * 3, cy + 6,
                       r);
        } else {
          // Normal Gövde
          tft.drawEllipse(cx, cy, b, b / 2, r);
        }

        // --- GÖZ EKLEME ---
        // Balığın gittiği yöne (yonX) göre kafada bir göz noktası
        int gozAcisi =
            (baliklar[i].tip == 9) ? 4 : 2; // Dip balığının gözü daha üstte
        int gozX = (baliklar[i].yonX == 1) ? cx + (b / 1.5) : cx - (b / 1.5);
        tft.fillCircle(gozX, cy - gozAcisi, 2,
                       r); // Kendi renginde parlak bir göz

        // --- HAREKETLİ AĞIZ/NEFES EFEKTİ ---
        if (millis() % 1000 < 500) { // Saniyede 1 kez ağız açıp kapama
          int agizX = (baliklar[i].yonX == 1) ? cx + b : cx - b;
          tft.drawLine(agizX, cy, agizX - (baliklar[i].yonX * 2), cy + 2,
                       TFT_BLACK);
        }

        // Kuyruk (Türe göre boyut)
        int kY = (baliklar[i].yonX == 1) ? -b : b;
        float kuyrukCarpani = (baliklar[i].tip == 9) ? 1.8 : 1.4;
        tft.drawLine(cx + kY, cy, cx + kY * kuyrukCarpani, cy + (b / 3), r);
        tft.drawLine(cx + kY, cy, cx + kY * kuyrukCarpani, cy - (b / 3), r);
      }
    } else if (millis() > baliklar[i].geriDonusZamani) {
      resetBalik(i);
    }
  }

  // --- DENİZANASI ANİMASYONU ---
  float nabiz = sin(denizAnasi.salinimZamani); // -1 ile +1 arası
  int semsiyeW = denizAnasi.boy + (nabiz * 3);
  int semsiyeH = denizAnasi.boy - (nabiz * 2);

  // Deniz Anasının eski izini tamamen kareyle sil
  int silW = (denizAnasi.boy + 3) * 2 + 10;
  int silH = (denizAnasi.boy + 5) * 2 + 12;
  tft.fillRect(denizAnasi.eskiX - silW / 2,
               denizAnasi.eskiY - denizAnasi.boy - 5, silW, silH, TFT_BLACK);

  denizAnasi.eskiX = (int)denizAnasi.x;
  denizAnasi.eskiY = (int)denizAnasi.y;
  denizAnasi.salinimZamani += 0.06;
  denizAnasi.y +=
      sin(denizAnasi.salinimZamani) * 1.5 + denizAnasi.hizY; // Dikey süzülme
  denizAnasi.x += denizAnasi.hizX;                           // Yatay sürüklenme

  if (denizAnasi.y < -50 || denizAnasi.x > 350) {
    denizAnasi.y = 260; // Ekrandan çıkınca dipten tekrar doğsun
    denizAnasi.x = random(50, 200);
  }

  // Yeni Şemsiye (Yarım Elips / Mantar Parçası) çizdirme
  for (int w = -semsiyeW; w <= semsiyeW; w++) {
    int maxH = sqrt(semsiyeW * semsiyeW - w * w) * ((float)semsiyeH / semsiyeW);
    tft.drawLine(denizAnasi.x + w, denizAnasi.y, denizAnasi.x + w,
                 denizAnasi.y - maxH, denizAnasi.renk);
  }

  // Dokunaçlar (Nefes alıp veren sarkaç kolları)
  for (int i = -1; i <= 1; i++) {
    int tX = denizAnasi.x + (i * semsiyeW / 2);
    int tY = denizAnasi.y;
    int tLen = denizAnasi.boy + (nabiz * 4) + 6;
    int ofs1 = sin(denizAnasi.salinimZamani + i) * 4;
    int ofs2 = sin(denizAnasi.salinimZamani - i) * 5;
    tft.drawLine(tX, tY, tX + ofs1, tY + tLen / 2, denizAnasi.renk);
    tft.drawLine(tX + ofs1, tY + tLen / 2, tX + ofs2, tY + tLen,
                 denizAnasi.renk);

    // Dokunaç uçlarına minik parıltı (Fosfor süsü)
    tft.drawPixel(tX + ofs2, tY + tLen + 1, 0xFFFF);
  }

  // Zemin Bitkilerini siyah olarak kendi yerlerine tekrar çizerek siliyoruz.
  // Çakıl taşları ve kayalar 225 ve aşağısında olduğu için çiçekleri sildiğimiz
  // (TFT_BLACK) başlangıç noktası Y=223 olmalı ki zemin dekorasyonlarına
  // dokunmasın.
  cizDetayliBitki(30, 224, 40, TFT_BLACK, eskiSuAkitisi);
  cizIskeletCicek(60, 224, 30, TFT_BLACK, eskiSuAkitisi * 0.6);
  cizIskeletCicek(95, 224, 35, TFT_BLACK, eskiSuAkitisi * 0.7);
  cizDetayliBitki(130, 224, 45, TFT_BLACK, eskiSuAkitisi * 0.85);
  cizDetayliBitki(175, 224, 50, TFT_BLACK, eskiSuAkitisi * 1.1);
  cizIskeletCicek(220, 224, 45, TFT_BLACK, eskiSuAkitisi * 0.9);
  cizIskeletCicek(255, 224, 25, TFT_BLACK, eskiSuAkitisi * 0.65);
  cizDetayliBitki(295, 224, 40, TFT_BLACK, eskiSuAkitisi * 0.8);

  // Zemin bitkilerinin yeni pozisyonlarını çiz (Sapların başı kayaların hemen
  // arkasında kalacak, 224. Y konumundan başlar)
  cizDetayliBitki(30, 224, 40, 0x03E0, suAkitisi);
  cizIskeletCicek(60, 224, 30, 0xF81F, suAkitisi * 0.6);
  cizIskeletCicek(95, 224, 35, 0xF81F, suAkitisi * 0.7);
  cizDetayliBitki(130, 224, 45, 0x03E0, suAkitisi * 0.85);
  cizDetayliBitki(175, 224, 50, 0x0400, suAkitisi * 1.1);
  cizIskeletCicek(220, 224, 45, 0xFFE0, suAkitisi * 0.9);
  cizIskeletCicek(255, 224, 25, 0xF81F, suAkitisi * 0.65);
  cizDetayliBitki(295, 224, 40, 0x03E0, suAkitisi * 0.8);

  // ZEMİN DEKORLARINI SÜREKLİ YENİLE (Görsel Derinlik Katmanı)
  cizZeminDekorlari();

  // --- HAZİNE SANDIĞI ANİMASYONU ---
  // Sandık Kapak Durumu Rastgelelik Zamanlayıcısı
  if (millis() - hazine.sonHareketZamani > hazine.beklemeSuresi) {
    hazine.acik = !hazine.acik;
    hazine.sonHareketZamani = millis();
    hazine.beklemeSuresi =
        hazine.acik ? random(1500, 3000) : random(6000, 12000);
  }

  // Kapak Kapalıyken Eski Açık Kapağın Yüzeyini Sil
  if (!hazine.acik) {
    tft.fillRect(hazine.x, hazine.y - 17, 30, 17, TFT_BLACK);
  }

  // Hazine Gövdesi (Sabit Tahta Sandık)
  tft.fillRect(hazine.x, hazine.y, 30, 16, 0x4100); // Koyu kahverengi
  tft.drawRect(hazine.x, hazine.y, 30, 16, 0xFE20); // Altın sarısı dış şerit
  tft.fillRect(hazine.x + 12, hazine.y + 4, 6, 8, 0xFE20); // Kilit mekanizması

  if (hazine.acik) {
    // Kapak Açık Gösterimi (Kapak geriye doğru yatmış hissi)
    tft.fillRect(hazine.x, hazine.y - 14, 30, 14, 0x4100);
    tft.drawRect(hazine.x, hazine.y - 14, 30, 14,
                 0x0000); // Kapağın içi karanlık
    tft.drawLine(hazine.x, hazine.y - 14, hazine.x + 30, hazine.y - 14,
                 0xFE20); // Altın sırma üstte kalır

    // Çıkan mücevher parıltısı (Turkuaz ve Pembe Elmaslar)
    tft.fillTriangle(hazine.x + 5, hazine.y, hazine.x + 12, hazine.y - 8,
                     hazine.x + 20, hazine.y, 0x07FF);
    tft.fillTriangle(hazine.x + 15, hazine.y, hazine.x + 22, hazine.y - 10,
                     hazine.x + 28, hazine.y, 0xFB2D);
  } else {
    // Kapalı Kapak (Üstü Düz)
    tft.fillRect(hazine.x, hazine.y - 4, 30, 4, 0x4100);
    tft.drawRect(hazine.x, hazine.y - 4, 30, 4, 0xFE20);
  }

  // --- BALONCUK SÜRÜSÜ (Sandık ile Etkileşimli) ---
  for (int i = 0; i < kabarcikSayisi; i++) {
    tft.drawCircle(kabarciklar[i].x, kabarciklar[i].y, 2, TFT_BLACK);
    kabarciklar[i].y -= (kabarciklar[i].hizY * 0.8); // Yukarı çıkar
    if (kabarciklar[i].y < -10) {
      if (hazine.acik && random(0, 10) < 4) {
        // SANDIK ETKİLEŞİMİ: Hazine açıksa %40 ihtimalle baloncuklar sandıktan
        // fışkırsın!
        kabarciklar[i].y = hazine.y - 5;
        kabarciklar[i].x = hazine.x + 15 + random(-8, 8);
      } else {
        kabarciklar[i].y = 224; // Normal zemin dipten doğan balon
        kabarciklar[i].x = random(0, 320);
      }
    }
    tft.drawCircle(kabarciklar[i].x, kabarciklar[i].y, 2, 0x7BEF);
  }

  // Planktonlar
  for (int i = 0; i < planktonSayisi; i++) {
    tft.drawPixel(planktonlar[i].x, planktonlar[i].y, TFT_BLACK);
    planktonlar[i].y +=
        (miknatisVar ? 3.0 : (planktonlar[i].hizY * 0.8)); // %20 yavas
    if (planktonlar[i].y > 224) { // Kayalara ulaşmadan sıfırlansın
      planktonlar[i].y = 0;
      planktonlar[i].x = random(0, 320);
    }
    tft.drawPixel(planktonlar[i].x, planktonlar[i].y,
                  (miknatisVar ? 0xFFFF : 0x3186));
  }

  delay(5);
}
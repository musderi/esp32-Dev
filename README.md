ESP32 Marauder - Özel Eğitim Sürümü

Bu proje, Mustafa Eren Dinç tarafından Eskişehir Teknik Üniversitesi'ndeki Bilgi Güvenliği Teknolojisi eğitimi kapsamında geliştirilmiş, eğitim amaçlı bir WiFi ve Bluetooth analiz aracıdır.

Projenin temel amacı, bettercap, aircrack-ng gibi popüler siber güvenlik araçlarının arkasındaki temel mekanikleri ve protokolleri (802.11 WiFi) anlamak ve C++/Arduino kullanarak gömülü bir sistem (ESP32) üzerinde bu mekanikleri sıfırdan uygulamaktır.

Bu proje, "nasıl çalıştığını" anlamakla ilgili bir mühendislik projesidir.

⚠️ Yasal Uyarı ve Etik Kullanım

Bu yazılım, yalnızca eğitim amaçlı ve yetkiniz dahilindeki ağlarda (örneğin, kendi ev ağınızda) test yapmak için tasarlanmıştır. Başkalarına ait ağlar üzerinde izinsiz olarak kullanılması yasa dışıdır ve etik değildir. Bu aracın kullanımından doğabilecek hiçbir yasal sorumluluk geliştiriciye (Mustafa Eren Dinç) ait değildir.

🎯 Temel Yetenekler

Bu özel sürüm, bir ESP32'nin donanım limitleri dahilinde aşağıdaki analiz ve simülasyon yeteneklerine sahiptir:

1. WiFi (802.11) Araçları

Gelişmiş Tarama: Aktif ve gizli WiFi ağlarını, sinyal güçlerini (RSSI), MAC adreslerini ve güvenlik yapılandırmalarını (WPA/WPA2/WEP/OPEN) listeler.

Protokol Seviyesi Saldırı Simülasyonları:

Deauthentication: Ham 802.11 Deauth yönetim paketleri göndererek ağdaki cihazların bağlantısını test eder (Hem genel/broadcast hem de hedefli).

Beacon Flood: Sahte Beacon paketleri yayınlayarak yüzlerce sahte "FakeAP" ağı oluşturur.

Jamming: Sürekli kanal değiştirerek deauth paketleri gönderir ve ortamdaki WiFi iletişimini bozmayı simüle eder.

Analiz Araçları:

Güvenlik Testi: Çevredeki ağları tarar ve (OPEN, WEP gibi) zayıf güvenlik yapılandırmalarına sahip ağlar hakkında bir risk raporu sunar.

Sinyal Analizi: Hangi WiFi kanallarının (1-13) daha yoğun veya boş olduğunu analiz ederek en iyi kanalı önerir.

2. Evil Portal (Captive Portal)

Sıfırdan Sunucu: ESP32 üzerinde çalışan bir DNS Sunucusu ve Web Sunucusu kullanarak sahte bir WiFi ağı (AP) oluşturur.

Phishing Simülasyonu: Ağa bağlanan kullanıcıyı sahte bir "Giriş Yap" sayfasına yönlendirir. Bu, bir "Captive Portal" mekanizmasının nasıl çalıştığını göstermek için kullanılır.

3. Bluetooth (BLE) Tarayıcı

BLE Cihaz Keşfi: Çevredeki Bluetooth Low Energy (BLE) cihazlarını (Akıllı saatler, kulaklıklar vb.) tarar.

Gelişmiş Analiz: Cihazların MAC adreslerini, RSSI değerlerini, Servis UUID'lerini ve üretici verilerini (Manufacturer Data) gösterir.

4. Paket Yakalama (Promiscuous Mode)

Gerçek Zamanlı Monitör: WiFi trafiğini "Promiscuous Mode"da dinler ve ham paketleri analiz eder.

Handshake Tespiti: WPA/WPA2 ağlarında EAPOL (el sıkışma) paketlerini tespit eder ve loglar.

Probe Request Analizi: Cihazların aktif olarak aradığı (daha önce bağlandığı) ağların isimlerini gösterir.

🛠️ Nasıl Kullanılır?

Gereksinimler

Donanım: Bir ESP32 geliştirme kartı (WROOM, WROVER vb.).

Yazılım: Arduino IDE.

Kütüphaneler: Arduino IDE'nin "Kütüphane Yöneticisi" (Library Manager) üzerinden aşağıdaki kütüphanelerin kurulu olması gerekir:

WiFi (ESP32 ile varsayılan gelir)

WebServer

DNSServer

BLEDevice (ESP32 BLE kütüphaneleri)

Kurulum

Bu repoyu klonlayın veya indirin.

ESP32_Marauder_v2_Optimized.ino dosyasını Arduino IDE ile açın.

Araçlar (Tools) menüsünden doğru ESP32 kart modelini (ESP32 Dev Module genellikle çalışır) ve doğru COM portunu seçin.

"Yükle" (Upload) butonuna basarak kodu ESP32'ye yükleyin.

Kullanım

Kod yüklendikten sonra, Arduino IDE'nin sağ üst köşesindeki "Seri Port Ekranı" (Serial Monitor) simgesine tıklayın.

Açılan pencerenin sağ alt köşesinden baud hızını 115200 olarak ayarlayın.

ESP32 üzerindeki "RST" tuşuna basın. ASCII art logosu ve ana menü ekrana gelecektir.

Kullanmak istediğiniz aracın numarasını veya harfini yazıp Enter'a basarak menülerde gezinebilirsiniz.

0 (sıfır) her zaman bir üst menüye veya ana menüye döner.

h (yardım) mevcut menünün seçeneklerini tekrar gösterir.

🧑‍💻 Yazar

Mustafa Eren Dinç - Eskişehir Teknik Üniversitesi, Bilgi Güvenliği Teknolojisi

LinkedIn: (https://www.linkedin.com/in/musderi)

📄 Lisans

Bu proje, eğitimsel ve kişisel kullanıma açıktır. MIT Lisansı altında lisanslanmıştır.

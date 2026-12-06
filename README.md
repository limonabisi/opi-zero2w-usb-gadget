# Orange Pi Zero 2W 1GB — Ultra-Hızlı USB Klavye + Mouse + Depolama İmajı

**Buildroot 2025.02 LTS** tabanlı, **~2–3 saniyede açılan** özel Linux imajı. Orange Pi Zero 2W (1GB, Allwinner H618) kartının OTG (`USB0`) portu üzerinden bilgisayara aynı anda üç USB aygıtı sunar:

1. **USB HID Klavye (`/dev/hidg0`)** — 8-byte Boot Klavye, Türkçe Q (`tr`) ve US (`us`) karakter desteği
2. **USB HID Mouse (`/dev/hidg1`)** — 3 tuş + X/Y + Tekerlek (4-byte rapor, akıcı hareket & sürükle-bırak)
3. **Okunabilir/Yazılabilir (RW) FAT32 USB Depolama (`/dev/mmcblk0p2`)** — PC'de standart çıkarılabilir USB bellek (`OPI_DRIVE`) olarak görünür

---

## Neden Çok Hızlı Açılıyor (~2–3 sn)?

- **U-Boot optimizasyonu (`uboot-fastboot.fragment`):** `CONFIG_BOOTDELAY=0`; bootloader içindeki yavaş USB veri yolu taraması, ağ/PXE ve HDMI/video başlatması kapatıldı.
- **Sadeleştirilmiş Linux Kernel (`linux-fastboot.fragment`):** Allwinner dışındaki tüm ARM64 SoC aileleri, DRM, ses, Wi-Fi/BT, PCI, KVM ve debug alt sistemleri çıkarıldı (`Image` ~40 MB yerine ~9 MB). Tüm USB OTG / `musb-hdrc` / `sun4i-usb-phy` / `configfs` / `f_hid` / `f_mass_storage` sürücüleri **`=y` (yerleşik)** derlendiği için `modprobe` gecikmesi sıfırdır.
- **Minimal BusyBox Init (`inittab` + `S01usb-gadget`):** Ağ, syslog, mdev/udev beklenmez (`CONFIG_DEVTMPFS_MOUNT=y`). İlk çalışan servis doğrudan USB Composite Gadget'ı bağlar.
- **Sıfır Python/Runtime Yükü (`opi-hid-tools`):** `hid-kbd`, `hid-mouse` ve `hid-ducky` araçları saf C ile ARM64 makine koduna derlenir (<2 ms başlama süresi).
- **Allwinner H618 MUSB Endpoint Uyumluluğu:** `musb-hdrc` donanımı EP0 hariç 5 endpoint sunar. Her iki HID fonksiyonunda `no_out_endpoint=1` ayarlandığı için toplam 4 endpoint (`Mass Storage: 1 IN + 1 OUT`, `Klavye: 1 IN`, `Mouse: 1 IN`) kullanılır ve Windows/Linux/macOS altında ek sürücü olmadan tanınır.
- **Otomatik DTB `peripheral` Garantisi:** `post-build.sh`, derlenen `sun50i-h618-orangepi-zero2w.dtb` içindeki `/soc/usb@5100000` düğümüne `fdtput` ile `dr_mode = "peripheral"` yazar.

---

## 1. İmajı Bulutta Üretme (GitHub Actions — Önerilen)

Bu projeyi GitHub'da yeni (public veya private) bir depoya yüklediğinizde `.img.gz` dosyası otomatik olarak derlenir:

1. GitHub'da yeni bir repo oluşturun (ör. `opi-zero2w-usb-gadget`).
2. Bu klasördeki tüm dosyaları repoya yükleyin (GitHub web arayüzünden yükleyebilir veya Git ile `push` yapabilirsiniz).
3. GitHub'da **Actions** sekmesine gidin → **Build Orange Pi Zero 2W Fast USB Gadget Image** → **Run workflow** butonuna basın.
4. İsterseniz şu seçenekleri doğrudan web arayüzünden seçebilirsiniz:
   - `storage_size_mb`: `256`, `512` (varsayılan), `1024`, `2048` veya `4096` MB
   - `disk_label`: USB bellek adı (varsayılan `OPI_DRIVE`, en fazla 11 karakter)
   - `keymap`: `tr` (Türkçe Q, varsayılan) veya `us`
   - `autorun_from_disk`: `1` (USB diskteki `payload.txt` açılışta çalışsın) veya `0`
5. Derleme (~10–20 dk; önbellek dolduktan sonra ~5–8 dk) bitince **Artifacts** bölümünden `opi-zero2w-fastgadget-512mb.zip` dosyasını indirip içindeki `.img.gz` dosyasını çıkarın.

### Yerel Linux / WSL2 / Docker ile Derleme (İsteğe Bağlı)

- **Linux / WSL2 (Ubuntu):**
  ```bash
  chmod +x build.sh
  STORAGE_SIZE_MB=1024 KEYMAP=tr ./build.sh
  ```
- **Docker:**
  ```bash
  docker build -t opi-gadget-builder .
  docker run --rm -v "$(pwd):/work" -e STORAGE_SIZE_MB=512 opi-gadget-builder
  ```

---

## 2. SD Karta Yazma ve Bağlantı

1. **Rufus**, **BalenaEtcher** veya **Raspberry Pi Imager** kullanarak `opi-zero2w-fastgadget-*.img.gz` dosyasını microSD karta yazın.
2. microSD kartı Orange Pi Zero 2W 1GB kartına takın.
3. **Doğru USB-C Portu (`USB0` / OTG):**
   - Veri aktarımı destekli (**data-capable**) bir USB-C kablosu ile kartın **OTG (`USB0`)** Type-C portunu PC'ye bağlayın.
   - **Güç Notu:** Bu imajda Wi-Fi/HDMI/GPU kapalı olduğu için kart ~250–350 mA çeker; çoğu PC'nin USB 3.0 portu tek kabloyla hem güç hem OTG veri bağlantısını besler. Eğer PC USB portunuz akımı sınırlayıp kartı resetlerse, 40-pin GPIO üzerinden harici `5V` ve `GND` (veya güç enjeksiyonlu Y kablo) verin.

Bağladığınızda ~2–3 saniye içinde PC'de:
- **HID Klavye**
- **HID Mouse**
- **`OPI_DRIVE` (FAT32 USB Bellek)**

aynı anda görünür.

---

## 3. Klavye & Mouse Komutlarını Kullanma

### Yöntem A — USB Diskteki `payload.txt` (En Kolay)

1. Kartı PC'ye takın, açılan **`OPI_DRIVE`** USB belleğindeki `payload.txt` dosyasını Not Defteri ile düzenleyip kaydedin (varsayılan olarak tüm örnekler `#` ile kapalıdır).
2. Kartı çıkarıp tekrar taktığınızda:
   - Orange Pi açılışta `/dev/mmcblk0p2` bölümünü **~20 ms salt-okunur** bağlar, `payload.txt` dosyasını RAM'e (`/tmp/payload.txt`) kopyalar ve **PC'ye vermeden önce hemen unmount eder** (sıfır FAT32 bozulma riski).
   - PC USB aygıtını tanıdığı anda (`UDC state == configured`) `hid-ducky` betiği otomatik olarak çalıştırır.

Örnek `payload.txt`:
```text
LAYOUT tr
DEFAULT_DELAY 30
DELAY 1000
GUI r
DELAY 400
STRINGLN notepad
DELAY 700
STRINGLN Merhaba! Türkçe Q karakterler (çğışöü) ve yollar C:\test\a_1 çalışıyor.
MOUSE_SMOOTH 180 90 15 10
MOUSE_CLICK left
```

### Yöntem B — Doğrudan CLI Araçları (UART0 `115200 8N1` veya `/etc/gadget/autorun.sh`)

```sh
# Klavye örnekleri (Türkçe Q ve US destekli)
hid-kbd --layout tr textln "Merhaba Dünya! https://example.com/a_b"
hid-kbd --layout tr combo GUI+r
hid-kbd --layout tr combo CTRL+SHIFT+ESC
hid-kbd --layout us text "hello world"
hid-kbd key ENTER

# Mouse örnekleri
hid-mouse move 100 -50
hid-mouse smooth 300 150 20 8
hid-mouse click left
hid-mouse click right
hid-mouse dblclick left
hid-mouse drag 200 0 left 20 10
hid-mouse scroll -5

# DuckyScript dosyasını elle çalıştırma
hid-ducky --layout tr /tmp/payload.txt
```

### USB Bellek Güvenli Yönetim Aracı (`gadget-ctl`)

FAT32 bir bölümü **aynı anda** hem PC hem Orange Pi yazma modunda bağlarsa dosya sistemi bozulur. Orange Pi içinden USB diske güvenli erişim için:

```sh
gadget-ctl status         # USB durumu, /dev/hidg0-1 ve disk bilgisini gösterir
gadget-ctl mount-local    # Diski PC'den güvenli çıkarıp /mnt/usbdisk'e bağlar
gadget-ctl attach-disk    # /mnt/usbdisk'i sync+umount edip diski tekrar PC'ye verir
gadget-ctl eject-disk     # Diski PC'den sanal olarak çıkarır
gadget-ctl rebind         # /etc/gadget/gadget.conf değişikliklerinden sonra gadget'ı yeniler
gadget-ctl format-disk    # /dev/mmcblk0p2 bölümünü temiz FAT32 olarak biçimlendirir
```

---

## Proje Dosya Yapısı

```text
.
├── .github/workflows/build-image.yml      # GitHub Actions otomatik .img.gz derleyici
├── build.sh                               # Tek komutlu Buildroot derleme scripti
├── Dockerfile                             # İsteğe bağlı Ubuntu 24.04 Docker ortamı
└── br2-external/                          # Buildroot dış ağacı (BR2_EXTERNAL)
    ├── configs/fastgadget.fragment        # orangepi_zero2w_defconfig üzerine hızlı-boot eki
    ├── board/orangepi-zero2w-gadget/
    │   ├── uboot-fastboot.fragment        # 0 sn bootdelay, USB/Net/Video kapalı
    │   ├── linux-fastboot.fragment        # H618 sade kernel + yerleşik MUSB/HID/MSC
    │   ├── extlinux.conf                  # Hızlı quiet boot parametreleri
    │   ├── genimage.cfg.in                # U-Boot + ext4 rootfs + FAT32 usbdisk şablonu
    │   ├── post-build.sh                  # DTB dr_mode=peripheral doğrulama & /boot kurulumu
    │   ├── post-image.sh                  # FAT32 usbdisk hazırlama & sdcard.img üretimi
    │   ├── usbdisk-template/              # İlk kurulumda USB belleğe konulan dosyalar
    │   └── rootfs-overlay/                # inittab, S01usb-gadget, gadget.conf, autorun.sh, gadget-ctl
    └── package/opi-hid-tools/             # Yerel C paketi (hid-kbd, hid-mouse, hid-ducky)
```

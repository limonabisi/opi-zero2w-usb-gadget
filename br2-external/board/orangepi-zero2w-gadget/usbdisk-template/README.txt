Orange Pi Zero 2W - Ultra-Fast USB Composite Gadget
===================================================

Bu USB bellek, Orange Pi Zero 2W kartinizin OTG (USB0) portu uzerinden
klavye (/dev/hidg0) ve mouse (/dev/hidg1) ile AYNI ANDA sunulan
okunabilir/yazilabilir FAT32 depolama alanidir.

Kullanilabilir Dosyalar:
- payload.txt : Açılışta otomatik çalıştırılabilen klavye/mouse komutları.
                (Varsayılan olarak tüm komutlar # ile yorum satırındadır.)

Önemli Notlar:
1. PC bu diske dosya yazdıktan sonra Orange Pi'nin yeni payload.txt dosyasını
   okuması için kartı yeniden başlatın (veya UART konsoldan `gadget-ctl` kullanın).
2. Dosya sistemi bozulmasını önlemek için Orange Pi, bu bölümü açılışta yalnızca
   ~20ms salt-okunur okuyup payload.txt dosyasını RAM'e kopyalar, hemen unmount
   eder ve ardından diski tamamen PC'ye (RW) devreder.
3. Klavye düzeni için payload.txt içinde `LAYOUT tr` (Türkçe Q) veya
   `LAYOUT us` (İngilizce US) satırını kullanabilirsiniz.
